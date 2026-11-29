/**
 * @file game_level9.c
 * @brief Level 9 (Prisons of Kessel) mission script.
 *
 * Lifecycle hooks (Initialize/Restart/Finalize/Tick, row 9 of the level
 * table aiSys_LevelFunctions_5E8738) plus the condition and timer
 * callbacks registered from game_Level9_Initialize_4E21E0: level start,
 * shield-generator sequence, rescue commence, prison-complete cues and
 * the four prisoner-loading timer chains (prisons A..D). The Tick
 * resolves the mission and the Evac_Shuttle health warnings.
 *
 * Original source: the Level9 object file of the game module (its source file name is not known).
 */

#include "game/game_level9.h"
#include "internal/game_level9_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level9_Initialize_4E21E0(void)
{
    game_Level9_FailLatch_653AF4 = 0;
    game_Level9_ShuttleHp35Latch_653AF0 = 0;
    game_Level9_ShuttleHp15Latch_653AF8 = 0;
    game_Level9_ShuttleHp2Latch_653AEC = 0;
    game_Level9_LostCount_653AFC = 0;
    mission_SetTieLaserTurnRate_40BB39(7.5f);
    mission_RegisterCondition_40B526(game_Level9_OnLevelStart_4E24DF, 0, 0, 1u, 1);
    mission_RegisterCondition_40B526(game_Level9_CueRebelsLocated_4E256B, 0, 0, 2u, 1);
    mission_RegisterCondition_40B526(game_Level9_ArmShieldGenSeq_4E258E, 0, 0, 3u, 1);
    mission_RegisterCondition_40B526(game_Level9_ArmRescueCommence_4E2639, 0, 0, 4u, 1);
    mission_RegisterCondition_40B526(game_Level9_OnPrison1Complete_4E26A1, 7u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level9_OnPrison2Complete_4E26DA, 8u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level9_OnPrison3Complete_4E2713, 9u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level9_CueLastGroupScanned_4E273A, 0xAu, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level9_OnAllPrisonsComplete_4E274B, 0xBu, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level9_CueShuttleUnderAttack_4E278C, 0, 0, 8u, 1);
    mission_RegisterCondition_40B526(game_Level9_CueClear_4E2772, 0, 0, 7u, 3);
    mission_RegisterCondition_40B526(game_Level9_PrisonALoadArm_4E27AC, 0, 0, 7u, 3);
    mission_RegisterCondition_40B526(game_Level9_PrisonBLoadArm_4E2860, 0, 0, 0x20u, 1);
    mission_RegisterCondition_40B526(game_Level9_PrisonCLoadArm_4E2923, 0, 0, 0xBu, 3);
    mission_RegisterCondition_40B526(game_Level9_PrisonDLoadArm_4E29E3, 0, 0, 0xEu, 3);
    mission_RegisterCondition_40B526(game_Level9_CueSeekerUpgrade_4E2AA3, 0x23u, 1, 0, 0);
    mission_SetClearPrimaryFlagBit_40B3CE(1, 2);
    mission_RegisterCondition_40B526(game_Level9_SetFlag120_4E2AB7, 2u, 1, 0, 0);
    return 0;
}

int __cdecl game_Level9_Restart_4E2397(void)
{
    return 0;
}

int __cdecl game_Level9_Finalize_4E239E(void)
{
    int counter37;

    counter37 = mission_GetCounter_40B390(37);
    game_Level9_LostCount_653AFC = mission_GetCounter_40B390(38) + counter37;
    mission_SetFriendlySaves_40B4FC(38 - game_Level9_LostCount_653AFC);
    return 0;
}

int __cdecl game_Level9_Tick_4E23D9(float dt)
{
    (void)dt;
    if (!game_Level9_FailLatch_653AF4 && mission_GetCounter_40B390(5) >= 1)
    {
        game_Level9_FailLatch_653AF4 = 1;
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_VE_LOST_THE_COMMANDOS_ABORT_356, 0.0f);
    }
    if (mission_GetGameSystemFlag_40B312(13) >= 1)
    {
        mission_SignalMissionComplete_40B4CC();
        mission_SetSecondaryFlagBit_40B426(1);
    }
    /* x87 fcomp + test ah,1: "< or unordered" -- a NaN percentage passes. */
    if (!(mission_GetBoxAiHealthPercent_40B8EE(EVAC_SHUTTLE_60955C) >= 35.0f) && !game_Level9_ShuttleHp35Latch_653AF0)
    {
        game_Level9_ShuttleHp35Latch_653AF0 = 1;
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_WHERE_S_OUR_COVER_11, 0.0f);
    }
    if (!(mission_GetBoxAiHealthPercent_40B8EE(EVAC_SHUTTLE_60956C) >= 15.0f) && !game_Level9_ShuttleHp15Latch_653AF8)
    {
        game_Level9_ShuttleHp15Latch_653AF8 = 1;
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_RE_TAKING_HEAVY_FIRE_26, 0.0f);
    }
    if (!(mission_GetBoxAiHealthPercent_40B8EE(EVAC_SHUTTLE_60957C) >= 2.0f) && !game_Level9_ShuttleHp2Latch_653AEC)
    {
        game_Level9_ShuttleHp2Latch_653AEC = 1;
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WEDGE_I_I_DON_T_THINK_I_CAN_ARGH_28, 0.0f);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Level-start / shield-generator / rescue-commence sequence.         */
/* ------------------------------------------------------------------ */

void __cdecl game_Level9_OnLevelStart_4E24DF(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_SWITCHING_POWER_TO_FRONT_270, 0.0f);
    mission_SetGameSystemFlag_40B2A3(15, 1);
    mission_SetGameSystemFlag_40B2A3(24, 1);
    mission_SetGameSystemFlag_40B2A3(25, 1);
    mission_SetGameSystemFlag_40B2A3(26, 1);
    mission_SetGameSystemFlag_40B2A3(27, 1);
    mission_SetGameSystemFlag_40B2A3(28, 1);
    mission_SetGameSystemFlag_40B2A3(29, 1);
    mission_SetGameSystemFlag_40B2A3(30, 1);
    mission_SetGameSystemFlag_40B2A3(31, 1);
    mission_SetGameSystemFlag_40B2A3(33, 1);
}

void __cdecl game_Level9_CueRebelsLocated_4E256B(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_R2_02_621, 1.5f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_ARE_RECEIVING_THE_DATA_FROM_18, 0.0f);
}

void __cdecl game_Level9_ArmShieldGenSeq_4E258E(void)
{
    mission_RegisterTimer_40B557(game_Level9_ShieldGenDialogue_4E25A5, 1.0f);
}

void __cdecl game_Level9_ShieldGenDialogue_4E25A5(void)
{
    if (!mission_GetGameSystemFlag_40B312(2) && mission_GetGameSystemFlag_40B312(6) == 1)
    {
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_GROUP_WE_HAVE_A_PROBLEM_19, 0.5f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_YOU_GOT_IT_594, 0.0f);
        mission_RegisterTimer_40B557(game_Level9_OnShieldGenDown_4E260F, 5.0f);
        mission_SetGameSystemFlag_40B2A3(33, 0);
        mission_SetClearPrimaryFlagBit_40B3CE(0, 2);
    }
}

void __cdecl game_Level9_OnShieldGenDown_4E260F(void)
{
    mission_SetGameSystemFlag_40B2A3(32, 1);
    mission_SetCutsceneCamera_40B57A(CAMERA_GEN_60958C);
    mission_SetGameSystemFlag_40B2A3(14, 1);
}

void __cdecl game_Level9_ArmRescueCommence_4E2639(void)
{
    mission_RegisterTimer_40B557(game_Level9_OnRescueCommence_4E2650, 4.0f);
}

void __cdecl game_Level9_OnRescueCommence_4E2650(void)
{
    if (mission_GetGameSystemFlag_40B312(2) == 1 && mission_GetGameSystemFlag_40B312(6) == 1)
    {
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THAT_GOT_IT_SHIELDS_DOWN_20, 0.0f);
        mission_AddCounter_40B360(6, 1);
        mission_SetSecondaryFlagBit_40B426(2);
        mission_SetGameSystemFlag_40B2A3(33, 0);
    }
}

/* ------------------------------------------------------------------ */
/*  Prison-complete / all-prisons-complete cues.                       */
/* ------------------------------------------------------------------ */

void __cdecl game_Level9_OnPrison1Complete_4E26A1(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_RESCUE_COMPLETE_22, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_MADINE_AND_HIS_747, 2.0f);
    mission_SetGameSystemFlag_40B2A3(121, 1);
    mission_QueueEventSong_40BBAA(5u);
}

void __cdecl game_Level9_OnPrison2Complete_4E26DA(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_RESCUE_COMPLETE_22, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_MADINE_AND_HIS_747, 2.0f);
    mission_SetGameSystemFlag_40B2A3(122, 1);
    mission_QueueEventSong_40BBAA(5u);
}

void __cdecl game_Level9_OnPrison3Complete_4E2713(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_RESCUE_COMPLETE_22, 0.0f);
    mission_SetGameSystemFlag_40B2A3(123, 1);
    mission_QueueEventSong_40BBAA(5u);
}

void __cdecl game_Level9_CueLastGroupScanned_4E273A(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_LAST_GROUP_SCANNED_HERE_WE_COME_23, 0.0f);
}

void __cdecl game_Level9_OnAllPrisonsComplete_4E274B(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THAT_S_IT_WE_ARE_ALL_DONE_HERE_24, 0.0f);
    mission_SetGameSystemFlag_40B2A3(124, 1);
    mission_QueueEventSong_40BBAA(7u);
}

void __cdecl game_Level9_CueClear_4E2772(void)
{
    if (!game_Level9_FailLatch_653AF4)
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THANKS_ROGUE_GROUP_I_M_CLEAR_7, 0.0f);
}

void __cdecl game_Level9_CueShuttleUnderAttack_4E278C(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_WHERE_S_OUR_COVER_11, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_CAN_T_SHAKE_THESE_TIES_27, 1.0f);
}

/* ------------------------------------------------------------------ */
/*  Prison A loading state machine (arm -> step1..4 -> done).          */
/* ------------------------------------------------------------------ */

void __cdecl game_Level9_PrisonALoadArm_4E27AC(void)
{
    mission_RegisterTimer_40B557(game_Level9_PrisonALoadStep1_4E27C3, 1.0f);
}

void __cdecl game_Level9_PrisonALoadStep1_4E27C3(void)
{
    mission_AddCounter_40B360(16, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonALoadStep2_4E27E6, 1.0f);
}

void __cdecl game_Level9_PrisonALoadStep2_4E27E6(void)
{
    mission_AddCounter_40B360(19, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonALoadStep3_4E2809, 13.0f);
}

void __cdecl game_Level9_PrisonALoadStep3_4E2809(void)
{
    mission_AddCounter_40B360(17, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonALoadStep4_4E282C, 1.0f);
}

void __cdecl game_Level9_PrisonALoadStep4_4E282C(void)
{
    mission_AddCounter_40B360(18, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonALoadDone_4E284F, 15.0f);
}

void __cdecl game_Level9_PrisonALoadDone_4E284F(void)
{
    mission_SetGameSystemFlag_40B2A3(20, 1);
}

/* ------------------------------------------------------------------ */
/*  Prison B loading state machine (arm -> step1..4 -> done).          */
/* ------------------------------------------------------------------ */

void __cdecl game_Level9_PrisonBLoadArm_4E2860(void)
{
    mission_RegisterTimer_40B557(game_Level9_PrisonBLoadStep1_4E2886, 1.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_REBELS_LOCATED_WE_RE_ON_OUR_WAY_628, 0.0f);
}

void __cdecl game_Level9_PrisonBLoadStep1_4E2886(void)
{
    mission_AddCounter_40B360(20, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonBLoadStep2_4E28A9, 1.0f);
}

void __cdecl game_Level9_PrisonBLoadStep2_4E28A9(void)
{
    mission_AddCounter_40B360(23, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonBLoadStep3_4E28CC, 15.0f);
}

void __cdecl game_Level9_PrisonBLoadStep3_4E28CC(void)
{
    mission_AddCounter_40B360(21, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonBLoadStep4_4E28EF, 1.0f);
}

void __cdecl game_Level9_PrisonBLoadStep4_4E28EF(void)
{
    mission_AddCounter_40B360(22, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonBLoadDone_4E2912, 22.0f);
}

void __cdecl game_Level9_PrisonBLoadDone_4E2912(void)
{
    mission_SetGameSystemFlag_40B2A3(21, 1);
}

/* ------------------------------------------------------------------ */
/*  Prison C loading state machine (arm -> step1..4 -> done).          */
/* ------------------------------------------------------------------ */

void __cdecl game_Level9_PrisonCLoadArm_4E2923(void)
{
    mission_RegisterTimer_40B557(game_Level9_PrisonCLoadStep1_4E2946, 1.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THANKS_ROGUE_GROUP_I_M_CLEAR_7, 0.0f);
}

void __cdecl game_Level9_PrisonCLoadStep1_4E2946(void)
{
    mission_AddCounter_40B360(24, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonCLoadStep2_4E2969, 1.0f);
}

void __cdecl game_Level9_PrisonCLoadStep2_4E2969(void)
{
    mission_AddCounter_40B360(27, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonCLoadStep3_4E298C, 15.0f);
}

void __cdecl game_Level9_PrisonCLoadStep3_4E298C(void)
{
    mission_AddCounter_40B360(25, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonCLoadStep4_4E29AF, 1.0f);
}

void __cdecl game_Level9_PrisonCLoadStep4_4E29AF(void)
{
    mission_AddCounter_40B360(26, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonCLoadDone_4E29D2, 19.0f);
}

void __cdecl game_Level9_PrisonCLoadDone_4E29D2(void)
{
    mission_SetGameSystemFlag_40B2A3(22, 1);
}

/* ------------------------------------------------------------------ */
/*  Prison D loading state machine (arm -> step1..4 -> done).          */
/* ------------------------------------------------------------------ */

void __cdecl game_Level9_PrisonDLoadArm_4E29E3(void)
{
    mission_RegisterTimer_40B557(game_Level9_PrisonDLoadStep1_4E2A06, 1.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THANKS_ROGUE_GROUP_I_M_CLEAR_7, 0.0f);
}

void __cdecl game_Level9_PrisonDLoadStep1_4E2A06(void)
{
    mission_AddCounter_40B360(28, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonDLoadStep2_4E2A29, 1.0f);
}

void __cdecl game_Level9_PrisonDLoadStep2_4E2A29(void)
{
    mission_AddCounter_40B360(31, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonDLoadStep3_4E2A4C, 30.0f);
}

void __cdecl game_Level9_PrisonDLoadStep3_4E2A4C(void)
{
    mission_AddCounter_40B360(29, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonDLoadStep4_4E2A6F, 1.0f);
}

void __cdecl game_Level9_PrisonDLoadStep4_4E2A6F(void)
{
    mission_AddCounter_40B360(30, 1);
    mission_RegisterTimer_40B557(game_Level9_PrisonDLoadDone_4E2A92, 38.0f);
}

void __cdecl game_Level9_PrisonDLoadDone_4E2A92(void)
{
    mission_SetGameSystemFlag_40B2A3(23, 1);
}

/* ------------------------------------------------------------------ */
/*  Bonus cue / misc flag.                                             */
/* ------------------------------------------------------------------ */

void __cdecl game_Level9_CueSeekerUpgrade_4E2AA3(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_SIR_WE_VE_FOUND_SOME_SEEKER_665, 0.0f);
}

void __cdecl game_Level9_SetFlag120_4E2AB7(void)
{
    mission_SetGameSystemFlag_40B2A3(120, 1);
}
