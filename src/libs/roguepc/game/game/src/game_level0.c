/**
 * @file game_level0.c
 * @brief Level 0 (Mos Eisley) mission script.
 *
 * Lifecycle hooks (Initialize/Restart/Finalize/Tick, row 0 of the level
 * table aiSys_LevelFunctions_5E8738) plus two one-shot condition
 * callbacks registered by game_Level0_Initialize_4DEC60. The Tick drives
 * the homestead/spaceport fail checks, the group-flag aggregation and the
 * timed intro dialogue sequence that leads into the "Mos Eisley is under
 * attack" cutscene.
 *
 * Original source: the Level0 object file of the game module (its source file name is not known).
 */

#include "game/game_level0.h"
#include "internal/game_level0_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level0_Initialize_4DEC60(void)
{
    game_Level0_IntroStep0Done_653A58 = 0;
    game_Level0_IntroStep1Done_653A5C = 0;
    game_Level0_IntroStep2Done_653A60 = 0;
    game_Level0_StayHereCueDone_653A64 = 0;
    game_Level0_WhatAreYouDoingCueDone_653A68 = 0;
    game_Level0_UnderAttackStarted_653A6C = 0;
    game_Level0_DialogueWait_653A70 = 0;
    mission_SetGameSystemFlag_40B2A3(97, 1);
    mission_SetGameSystemFlag_40B2A3(98, 1);
    mission_SetGameSystemFlag_40B2A3(5, 1);
    mission_RegisterCondition_40B526(game_Level0_SetMissionCounter_4DF44A, 0, 0, 1u, 21);
    mission_RegisterCondition_40B526(game_Level0_CueR2Chatter_4DF40F, 0, 0, 0x14u, 1);
    mission_SetTieLaserTurnRate_40BB39(7.5f);
    mission_SetGameSystemFlag_40B2A3(60, 1);
    mission_SetFloatRegReturnPrev_40B461(2, 0.0f);
    mission_SetClearPrimaryFlagBit_40B3CE(1, 1);
    mission_SetClearPrimaryFlagBit_40B3CE(1, 2);
    mission_SetClearPrimaryFlagBit_40B3CE(1, 3);
    mission_SetClearPrimaryFlagBit_40B3CE(1, 4);
    return 0;
}

int __cdecl game_Level0_Restart_4DED52(void)
{
    return 0;
}

int __cdecl game_Level0_Tick_4DED59(float dt)
{
    (void)dt;
    if (mission_GetCounter_40B390(2) >= 3)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_VE_FAILED_THE_HOMESTEADS_HAVE_553, 0.3f);
        return 0;
    }
    if (mission_GetCounter_40B390(3) >= 9)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_VE_FAILED_THE_SPACEPORT_HAS_554, 0.3f);
        return 0;
    }
    if (mission_GetCounter_40B390(10) >= 6)
    {
        mission_SetSecondaryFlagBit_40B426(3);
        mission_SetSecondaryFlagBit_40B426(4);
        mission_SignalMissionComplete_40B4CC();
        return 0;
    }
    if (mission_GetFloatReg_40B452(2) >= 29.0f
        && mission_GetDistanceBoxToPlayer_40B596(ROGUE_10_609220) >= 32.0f
        && mission_GetBoxLifeCount_40B838(ROGUE_10_60922C) >= 1)
    {
        mission_DamageBox_40B94E(ROGUE_10_609238, 30);
    }
    if (mission_GetFloatReg_40B452(6) >= 6.0f
        && mission_GetGameSystemFlag_40B312(60) == 1
        && game_Level0_UnderAttackStarted_653A6C == 1)
    {
        mission_SetGameSystemFlag_40B2A3(60, 0);
        mission_SetGameSystemFlag_40B2A3(61, 1);
    }
    if (mission_GetGameSystemFlag_40B312(31) == 1
        && mission_GetGameSystemFlag_40B312(24) == 1
        && mission_GetGameSystemFlag_40B312(25) == 1
        && !mission_GetGameSystemFlag_40B312(51))
    {
        mission_SetGameSystemFlag_40B2A3(51, 1);
    }
    if (mission_GetGameSystemFlag_40B312(38) == 1
        && mission_GetGameSystemFlag_40B312(39) == 1
        && mission_GetGameSystemFlag_40B312(27) == 1
        && mission_GetGameSystemFlag_40B312(28) == 1
        && mission_GetGameSystemFlag_40B312(29) == 1
        && !mission_GetGameSystemFlag_40B312(52))
    {
        mission_SetGameSystemFlag_40B2A3(52, 1);
    }
    if (mission_GetGameSystemFlag_40B312(32) == 1
        && mission_GetGameSystemFlag_40B312(33) == 1
        && mission_GetGameSystemFlag_40B312(40) == 1
        && mission_GetGameSystemFlag_40B312(41) == 1
        && mission_GetGameSystemFlag_40B312(42) == 1
        && mission_GetGameSystemFlag_40B312(43) == 1
        && !mission_GetGameSystemFlag_40B312(53))
    {
        mission_SetGameSystemFlag_40B2A3(53, 1);
    }
    if (mission_GetGameSystemFlag_40B312(34) == 1
        && mission_GetGameSystemFlag_40B312(35) == 1
        && mission_GetGameSystemFlag_40B312(45) == 1
        && mission_GetGameSystemFlag_40B312(46) == 1
        && mission_GetGameSystemFlag_40B312(47) == 1
        && !mission_GetGameSystemFlag_40B312(54))
    {
        mission_SetGameSystemFlag_40B2A3(54, 1);
    }
    if (mission_GetGameSystemFlag_40B312(36) == 1
        && mission_GetGameSystemFlag_40B312(37) == 1
        && !mission_GetGameSystemFlag_40B312(55))
    {
        mission_SetGameSystemFlag_40B2A3(55, 1);
    }
    if (mission_GetGameSystemFlag_40B312(24) == 1
        && mission_GetGameSystemFlag_40B312(25) == 1
        && !mission_GetGameSystemFlag_40B312(26))
    {
        mission_SetGameSystemFlag_40B2A3(26, 1);
    }
    if (mission_GetGameSystemFlag_40B312(27) == 1
        && mission_GetGameSystemFlag_40B312(28) == 1
        && mission_GetGameSystemFlag_40B312(29) == 1
        && !mission_GetGameSystemFlag_40B312(30))
    {
        mission_SetGameSystemFlag_40B2A3(30, 1);
    }
    if (mission_GetGameSystemFlag_40B312(40) == 1
        && mission_GetGameSystemFlag_40B312(41) == 1
        && mission_GetGameSystemFlag_40B312(42) == 1
        && mission_GetGameSystemFlag_40B312(43) == 1
        && !mission_GetGameSystemFlag_40B312(44))
    {
        mission_SetGameSystemFlag_40B2A3(44, 1);
    }
    if (mission_GetGameSystemFlag_40B312(45) == 1
        && mission_GetGameSystemFlag_40B312(46) == 1
        && mission_GetGameSystemFlag_40B312(47) == 1
        && !mission_GetGameSystemFlag_40B312(48))
    {
        mission_SetGameSystemFlag_40B2A3(48, 1);
    }
    if (game_Level0_DialogueWait_653A70 == 1)
        game_Level0_DialogueWait_653A70 = !(mission_GetFloatReg_40B452(7) >= 6.0f); /* NaN keeps the latch (test ah,1) */
    if (game_Level0_DialogueWait_653A70)
        return 0;
    if (!game_Level0_IntroStep0Done_653A58)
    {
        game_Level0_IntroStep0Done_653A58 = 1;
        game_Level0_DialogueWait_653A70 = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 5.0f);
        return 0;
    }
    if (game_Level0_IntroStep0Done_653A58 == 1 && !game_Level0_IntroStep1Done_653A5C)
    {
        game_Level0_IntroStep1Done_653A5C = 1;
        game_Level0_DialogueWait_653A70 = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_LUKE_I_THINK_WE_VE_GOT_A_PROBLEM_548, 0.3f);
        return 0;
    }
    if (game_Level0_IntroStep1Done_653A5C == 1 && !game_Level0_IntroStep2Done_653A60)
    {
        game_Level0_IntroStep2Done_653A60 = 1;
        game_Level0_DialogueWait_653A70 = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 5.0f);
        mission_SetClearPrimaryFlagBit_40B3CE(0, 1);
        mission_SetClearPrimaryFlagBit_40B3CE(0, 2);
        return 0;
    }
    if (!mission_GetGameSystemFlag_40B312(31)
        && !mission_GetGameSystemFlag_40B312(5)
        && !mission_GetGameSystemFlag_40B312(26)
        && !game_Level0_StayHereCueDone_653A64)
    {
        game_Level0_StayHereCueDone_653A64 = 1;
        game_Level0_DialogueWait_653A70 = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 1.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_LUKE_WE_VE_GOT_TO_STAY_HERE_AND_549, 0.3f);
        return 0;
    }
    if (mission_GetGameSystemFlag_40B312(22) == 1 && !game_Level0_WhatAreYouDoingCueDone_653A68)
    {
        game_Level0_WhatAreYouDoingCueDone_653A68 = 1;
        game_Level0_DialogueWait_653A70 = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_SKYWALKER_WHAT_ARE_YOU_DOING_496, 0.3f);
        return 0;
    }
    if (mission_GetCounter_40B390(1) < 21 || game_Level0_UnderAttackStarted_653A6C)
        return 0;
    game_Level0_UnderAttackStarted_653A6C = 1;
    game_Level0_DialogueWait_653A70 = 1;
    mission_SetSecondaryFlagBit_40B426(1);
    mission_SetSecondaryFlagBit_40B426(2);
    mission_SetCutsceneCamera_40B57A(CAMERA_POSITION_01_609244);
    mission_SetFloatRegReturnPrev_40B461(6, 0.0f);
    mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_MOS_EISLEY_IS_UNDER_ATTACK_WE_552, 2.0f);
    mission_SetClearPrimaryFlagBit_40B3CE(0, 3);
    mission_SetClearPrimaryFlagBit_40B3CE(0, 4);
    mission_QueueEventSong_40BBAA(4u);
    return 0;
}

int __cdecl game_Level0_Finalize_4DF3D7(void)
{
    int counter2;
    int lossTotal;

    counter2 = mission_GetCounter_40B390(2);
    lossTotal = mission_GetCounter_40B390(3) + counter2;
    mission_SetFriendlySaves_40B4FC(51 - lossTotal);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Dialogue / mission counter.                                        */
/* ------------------------------------------------------------------ */

void __cdecl game_Level0_CueR2Chatter_4DF40F(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_R2_03_622, 0.3f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_LU21I16_328, 0.3f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_R2_05_624, 0.3f);
}

void __cdecl game_Level0_SetMissionCounter_4DF44A(void)
{
    mission_SetCounterReturnPrev_40B331(115, 6);
}
