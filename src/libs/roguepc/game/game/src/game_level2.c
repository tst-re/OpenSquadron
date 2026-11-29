/**
 * @file game_level2.c
 * @brief Level 2 (Nonnah) mission script.
 *
 * Lifecycle hooks (Initialize/Restart/Finalize/Tick, row 2 of the level
 * table aiSys_LevelFunctions_5E8738), the EnterLevelMusic helper and the
 * condition/timer callbacks registered by game_Level2_Initialize_4DF6D0:
 * per-search-location dialogue cues (protect crew, take out tanks, keep
 * searching, Nonnah under attack) and the found-ship timers. The Tick
 * drives the three-location search for the Nonnah.
 *
 * Original source: the Level2 object file of the game module (its source file name is not known).
 */

#include "game/game_level2.h"
#include "internal/game_level2_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level2_Initialize_4DF6D0(void)
{
    game_Level2_SearchLocFoundA_653A80 = 0;
    game_Level2_SearchLocFoundB_653A84 = 0;
    game_Level2_SearchLocFoundC_653A88 = 0;
    mission_SetTieLaserTurnRate_40BB39(7.5f);
    mission_SetGameSystemFlag_40B2A3(32, 1);
    mission_RegisterCondition_40B526(game_Level2_CueTiesInbound_4DFFC7, 0, 0, 0x3Du, 1);
    mission_RegisterCondition_40B526(game_Level2_CueProtectCrewA_4DFFDB, 4u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level2_CueProtectCrewB_4DFFEF, 5u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level2_CueProtectCrewC_4E0003, 6u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level2_CueTakeOutTanksA_4E0017, 0x40u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level2_CueTakeOutTanksB_4E002B, 0x41u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level2_CueTakeOutTanksC_4E003F, 0x42u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level2_CueKeepSearchingA_4E0053, 1u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level2_CueKeepSearchingB_4E0088, 2u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level2_CueKeepSearchingC_4E00BD, 3u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level2_CueNonnahAttackedA_4E00F2, 0x3Du, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level2_CueNonnahAttackedB_4E0121, 0x3Eu, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level2_CueNonnahAttackedC_4E014A, 0x3Fu, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level2_ArmFoundShipTimerA_4E0173, 0, 0, 0xBu, 4);
    mission_RegisterCondition_40B526(game_Level2_ArmFoundShipTimerB_4E01C7, 0, 0, 0xCu, 4);
    mission_RegisterCondition_40B526(game_Level2_ArmFoundShipTimerC_4E021B, 0, 0, 0xDu, 4);
    mission_SetClearPrimaryFlagBit_40B3CE(1, 3);
    return 0;
}

int __cdecl game_Level2_Restart_4DF86A(void)
{
    return 0;
}

int __cdecl game_Level2_Finalize_4DF871(void)
{
    int counter40;

    counter40 = mission_GetCounter_40B390(40);
    mission_SetFriendlySaves_40B4FC(1 - counter40);
    return 0;
}

int __cdecl game_Level2_Tick_4DF899(float dt)
{
    int16_t randomPick;

    (void)dt;

    if (mission_GetGameSystemFlag_40B312(101) == 1 && mission_GetFloatReg_40B452(7) >= 6.0f)
        mission_SetGameSystemFlag_40B2A3(101, 0);

    if (mission_GetGameSystemFlag_40B312(101))
        goto label_30;

    if (mission_GetGameSystemFlag_40B312(1) == 1
        && !mission_GetGameSystemFlag_40B312(99)
        && mission_GetGameSystemFlag_40B312(7) == 1
        && !mission_GetGameSystemFlag_40B312(100))
    {
        goto label_22;
    }
    if (mission_GetGameSystemFlag_40B312(100) == 1)
        mission_SignalMissionFailed_40B4AD();
    if (mission_GetGameSystemFlag_40B312(2) == 1
        && !mission_GetGameSystemFlag_40B312(99)
        && mission_GetGameSystemFlag_40B312(8) == 1
        && !mission_GetGameSystemFlag_40B312(100))
    {
        goto label_22;
    }
    if (mission_GetGameSystemFlag_40B312(100) != 1)
    {
        if (mission_GetGameSystemFlag_40B312(3) != 1
            || mission_GetGameSystemFlag_40B312(99)
            || mission_GetGameSystemFlag_40B312(9) != 1
            || mission_GetGameSystemFlag_40B312(100))
        {
            goto label_23;
        }
    label_22:
        mission_SetGameSystemFlag_40B2A3(100, 1);
        mission_SetGameSystemFlag_40B2A3(101, 1);
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_RETURN_TO_BASE_COMMANDER_85, 0.0f);
        return 0;
    }
    mission_SignalMissionFailed_40B4AD();
label_23:
    if (mission_GetGameSystemFlag_40B312(100) == 1)
        mission_SignalMissionFailed_40B4AD();
    if (mission_GetCounter_40B390(40) >= 1 && !mission_GetGameSystemFlag_40B312(109))
    {
        mission_SetGameSystemFlag_40B2A3(109, 1);
        mission_SetGameSystemFlag_40B2A3(101, 1);
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_VE_JUST_LOST_CONTACT_WITH_THE_86, 0.0f);
        return 0;
    }
    if (mission_GetGameSystemFlag_40B312(109) == 1)
        mission_SignalMissionFailed_40B4AD();

label_30:
    if (mission_GetGameSystemFlag_40B312(128) == 1 && !mission_GetGameSystemFlag_40B312(127))
    {
        mission_SetGameSystemFlag_40B2A3(127, 1);
        randomPick = mission_RandRange_40B49C(3);
        mission_SetGameSystemFlag_40B2A3(randomPick + 1, 1);
    }
    if (!mission_GetGameSystemFlag_40B312(59) && mission_GetFloatReg_40B452(1) >= 100.0f)
    {
        if (mission_GetGameSystemFlag_40B312(1) == 1 && !mission_GetGameSystemFlag_40B312(7))
        {
            mission_SetGameSystemFlag_40B2A3(21, 1);
            mission_SetGameSystemFlag_40B2A3(59, 1);
            mission_SetClearPrimaryFlagBit_40B3CE(0, 3);
        }
        if (mission_GetGameSystemFlag_40B312(2) == 1 && !mission_GetGameSystemFlag_40B312(8))
        {
            mission_SetGameSystemFlag_40B2A3(22, 1);
            mission_SetGameSystemFlag_40B2A3(59, 1);
            mission_SetClearPrimaryFlagBit_40B3CE(0, 3);
        }
        if (mission_GetGameSystemFlag_40B312(3) == 1 && !mission_GetGameSystemFlag_40B312(9))
        {
            mission_SetGameSystemFlag_40B2A3(23, 1);
            mission_SetGameSystemFlag_40B2A3(59, 1);
            mission_SetClearPrimaryFlagBit_40B3CE(0, 3);
        }
    }
    if (!mission_GetGameSystemFlag_40B312(60) && mission_GetFloatReg_40B452(2) >= 60.0f)
    {
        if (mission_GetGameSystemFlag_40B312(1) == 1)
        {
            mission_SetGameSystemFlag_40B2A3(11, 1);
            mission_SetGameSystemFlag_40B2A3(60, 1);
        }
        if (mission_GetGameSystemFlag_40B312(2) == 1)
        {
            mission_SetGameSystemFlag_40B2A3(12, 1);
            mission_SetGameSystemFlag_40B2A3(60, 1);
        }
        if (mission_GetGameSystemFlag_40B312(3) == 1)
        {
            mission_SetGameSystemFlag_40B2A3(13, 1);
            mission_SetGameSystemFlag_40B2A3(60, 1);
        }
    }
    if (mission_GetGameSystemFlag_40B312(99) == 1
        && mission_GetGameSystemFlag_40B312(1) == 1
        && !game_Level2_SearchLocFoundA_653A80)
    {
        game_Level2_SearchLocFoundA_653A80 = 1;
        mission_SetCutsceneCamera_40B57A(CAMERA_01_609274);
        mission_SetSecondaryFlagBit_40B426(2);
        game_Level2_EnterLevelMusic_4DFFA4();
    }
    if (mission_GetGameSystemFlag_40B312(99) == 1
        && mission_GetGameSystemFlag_40B312(2) == 1
        && !game_Level2_SearchLocFoundB_653A84)
    {
        game_Level2_SearchLocFoundB_653A84 = 1;
        mission_SetCutsceneCamera_40B57A(CAMERA_02_609280);
        mission_SetSecondaryFlagBit_40B426(2);
        game_Level2_EnterLevelMusic_4DFFA4();
    }
    if (mission_GetGameSystemFlag_40B312(99) == 1
        && mission_GetGameSystemFlag_40B312(3) == 1
        && !game_Level2_SearchLocFoundC_653A88)
    {
        game_Level2_SearchLocFoundC_653A88 = 1;
        mission_SetCutsceneCamera_40B57A(CAMERA_03_60928C);
        mission_SetSecondaryFlagBit_40B426(2);
        game_Level2_EnterLevelMusic_4DFFA4();
    }
    if (!mission_GetGameSystemFlag_40B312(31)
        && mission_GetGameSystemFlag_40B312(1) == 1
        && mission_GetGameSystemFlag_40B312(4) == 1
        && mission_GetGameSystemFlag_40B312(99) == 1)
    {
        mission_SetFloatRegReturnPrev_40B461(1, 0.0f);
        mission_SetFloatRegReturnPrev_40B461(2, 0.0f);
        mission_SetGameSystemFlag_40B2A3(31, 1);
    }
    if (mission_GetGameSystemFlag_40B312(4) == 1 && !mission_GetGameSystemFlag_40B312(102))
    {
        mission_SetGameSystemFlag_40B2A3(102, 1);
        mission_SetSecondaryFlagBit_40B426(1);
    }
    if (!mission_GetGameSystemFlag_40B312(31)
        && mission_GetGameSystemFlag_40B312(2) == 1
        && mission_GetGameSystemFlag_40B312(5) == 1
        && mission_GetGameSystemFlag_40B312(99) == 1)
    {
        mission_SetFloatRegReturnPrev_40B461(1, 0.0f);
        mission_SetFloatRegReturnPrev_40B461(2, 0.0f);
        mission_SetGameSystemFlag_40B2A3(31, 1);
    }
    if (mission_GetGameSystemFlag_40B312(5) == 1 && !mission_GetGameSystemFlag_40B312(102))
    {
        mission_SetGameSystemFlag_40B2A3(102, 1);
        mission_SetSecondaryFlagBit_40B426(1);
    }
    if (!mission_GetGameSystemFlag_40B312(31)
        && mission_GetGameSystemFlag_40B312(3) == 1
        && mission_GetGameSystemFlag_40B312(6) == 1
        && mission_GetGameSystemFlag_40B312(99) == 1)
    {
        mission_SetFloatRegReturnPrev_40B461(1, 0.0f);
        mission_SetFloatRegReturnPrev_40B461(2, 0.0f);
        mission_SetGameSystemFlag_40B2A3(31, 1);
    }
    if (mission_GetGameSystemFlag_40B312(6) == 1 && !mission_GetGameSystemFlag_40B312(102))
    {
        mission_SetGameSystemFlag_40B2A3(102, 1);
        mission_SetSecondaryFlagBit_40B426(1);
    }
    if (mission_GetGameSystemFlag_40B312(31) == 1
        && mission_GetGameSystemFlag_40B312(32) == 1
        && mission_GetGameSystemFlag_40B312(33) == 1
        && mission_GetGameSystemFlag_40B312(99) == 1)
    {
        mission_SignalMissionComplete_40B4CC();
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Level-entry / inbound-TIEs cue.                                    */
/* ------------------------------------------------------------------ */

void __cdecl game_Level2_EnterLevelMusic_4DFFA4(void)
{
    mission_SetGameSystemFlagList_40B2D5(NOP_609270, 0);
    mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_609298, 0);
}

void __cdecl game_Level2_CueTiesInbound_4DFFC7(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_AM_PICKING_UP_MULTIPLE_SIGNALS_164, 0.0f);
}

/* ------------------------------------------------------------------ */
/*  Protect-crew dialogue (3 search locations).                        */
/* ------------------------------------------------------------------ */

void __cdecl game_Level2_CueProtectCrewA_4DFFDB(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_OKAY_ROGUES_LET_S_KEEP_THE_CREW_313, 0.0f);
}

void __cdecl game_Level2_CueProtectCrewB_4DFFEF(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_OKAY_ROGUES_LET_S_KEEP_THE_CREW_313, 0.0f);
}

void __cdecl game_Level2_CueProtectCrewC_4E0003(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_OKAY_ROGUES_LET_S_KEEP_THE_CREW_313, 0.0f);
}

/* ------------------------------------------------------------------ */
/*  Take-out-tanks dialogue (3 search locations).                      */
/* ------------------------------------------------------------------ */

void __cdecl game_Level2_CueTakeOutTanksA_4E0017(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_TAKE_OUT_THOSE_TANKS_501, 0.0f);
}

void __cdecl game_Level2_CueTakeOutTanksB_4E002B(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_TAKE_OUT_THOSE_TANKS_501, 0.0f);
}

void __cdecl game_Level2_CueTakeOutTanksC_4E003F(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_TAKE_OUT_THOSE_TANKS_501, 0.0f);
}

/* ------------------------------------------------------------------ */
/*  Keep-searching dialogue (3 search locations).                      */
/* ------------------------------------------------------------------ */

void __cdecl game_Level2_CueKeepSearchingA_4E0053(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THROTTLE_UP_ROGUES_WE_HAVE_TO_312, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_RIGHT_WITH_YOU_BOSS_495, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_STAY_LOW_269, 1.0f);
}

void __cdecl game_Level2_CueKeepSearchingB_4E0088(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THROTTLE_UP_ROGUES_WE_HAVE_TO_312, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_RIGHT_WITH_YOU_BOSS_495, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_STAY_LOW_269, 1.0f);
}

void __cdecl game_Level2_CueKeepSearchingC_4E00BD(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THROTTLE_UP_ROGUES_WE_HAVE_TO_312, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_RIGHT_WITH_YOU_BOSS_495, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_STAY_LOW_269, 1.0f);
}

/* ------------------------------------------------------------------ */
/*  Nonnah-under-attack dialogue (3 search locations).                 */
/* ------------------------------------------------------------------ */

void __cdecl game_Level2_CueNonnahAttackedA_4E00F2(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THE_NONNAH_IS_REPORTING_THAT_THEY_83, 3.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_COPY_37, 0.5f);
    mission_SetGameSystemFlag_40B2A3(110, 1);
}

void __cdecl game_Level2_CueNonnahAttackedB_4E0121(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THE_NONNAH_IS_REPORTING_THAT_THEY_83, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_COPY_37, 0.0f);
    mission_SetGameSystemFlag_40B2A3(111, 1);
}

void __cdecl game_Level2_CueNonnahAttackedC_4E014A(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THE_NONNAH_IS_REPORTING_THAT_THEY_83, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_COPY_37, 0.0f);
    mission_SetGameSystemFlag_40B2A3(112, 1);
}

/* ------------------------------------------------------------------ */
/*  Found-ship cutscene timers (3 search locations).                   */
/* ------------------------------------------------------------------ */

void __cdecl game_Level2_ArmFoundShipTimerA_4E0173(void)
{
    mission_RegisterTimer_40B557(game_Level2_OnShipFoundA_4E018A, 1.5f);
}

void __cdecl game_Level2_OnShipFoundA_4E018A(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_INBOUND_FIGHTERS_285, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_COPY_483, 0.5f);
    mission_SetCutsceneCamera_40B57A(CAMERA_04_6092B0);
    mission_QueueEventSong_40BBAA(3u);
}

void __cdecl game_Level2_ArmFoundShipTimerB_4E01C7(void)
{
    mission_RegisterTimer_40B557(game_Level2_OnShipFoundB_4E01DE, 1.5f);
}

void __cdecl game_Level2_OnShipFoundB_4E01DE(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_INBOUND_FIGHTERS_285, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_COPY_483, 0.5f);
    mission_SetCutsceneCamera_40B57A(CAMERA_05_6092BC);
    mission_QueueEventSong_40BBAA(3u);
}

void __cdecl game_Level2_ArmFoundShipTimerC_4E021B(void)
{
    mission_RegisterTimer_40B557(game_Level2_OnShipFoundC_4E0232, 1.5f);
}

void __cdecl game_Level2_OnShipFoundC_4E0232(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_INBOUND_FIGHTERS_285, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_COPY_483, 0.5f);
    mission_SetCutsceneCamera_40B57A(CAMERA_06_6092C8);
    mission_QueueEventSong_40BBAA(3u);
}
