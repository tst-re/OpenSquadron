/**
 * @file game_level4.c
 * @brief Level 4 (Gerrard V) mission script.
 *
 * Lifecycle hooks (Initialize/Restart/Finalize/Tick, row 4 of the level
 * table aiSys_LevelFunctions_5E8738) plus the condition and timer
 * callbacks registered from game_Level4_Initialize_4E0B10: Y-wing escort
 * dialogue, the Wedge/128th cutscene (Y-wing spline switch, cutscene TIE
 * kill) and the counter-31 phase machine whose timers damage the Y-wing
 * boxes Y_Wing_uno/dos/tres (DamageYWingUno/Dos/Tres).
 *
 * Original source: the Level4 object file of the game module (its source file name is not known).
 */

#include "game/game_level4.h"
#include "internal/game_level4_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level4_Initialize_4E0B10(void)
{
    game_Level4_YachtsClear_653AA8 = 0;
    game_Level4_Squadron128CueLatch_653AA0 = 0;
    game_Level4_ClearCueLatch_653A94 = 0;
    game_Level4_Phase1Armed_653A98 = 0;
    game_Level4_Phase2Armed_653AA4 = 0;
    game_Level4_FailLatch_653AAC = 0;
    game_Level4_DosHitLatch_653AB0 = 0;
    game_Level4_TresHitLatch_653A9C = 0;
    mission_RegisterCondition_40B526(game_Level4_CueOneDown_4E0ED1, 0xAu, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level4_CueNiceShot_4E0F8E, 0x1Eu, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level4_CueAccelerate_4E10B2, 2u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level4_WedgeCutscene_4E0FA2, 0xCu, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level4_CueWheresCover_4E0EE0, 0, 0, 0xFu, 1);
    mission_RegisterCondition_40B526(game_Level4_CueNeedYWings_4E0F23, 0, 0, 0xFu, 2);
    mission_RegisterCondition_40B526(game_Level4_CueGoldSquadronLost_4E0F66, 0, 0, 0xFu, 3);
    mission_RegisterCondition_40B526(game_Level4_CueGoodWork_4E0F7A, 0, 0, 0x1Du, 2);
    mission_RegisterCondition_40B526(game_Level4_OnYachtsClear_4E1076, 3u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level4_CueBombsUpgrade_4E109E, 4u, 1, 0, 0);
    mission_RegisterTimer_40B557(game_Level4_ArmPhase1_4E10D8, 7.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_REMEMBER_LET_THE_Y_WINGS_TAKE_674, 2.0f);
    return 0;
}

int __cdecl game_Level4_Restart_4E0C5D(void)
{
    return 0;
}

int __cdecl game_Level4_Finalize_4E0C64(void)
{
    int counter40;
    int lossTotal;

    counter40 = mission_GetCounter_40B390(40);
    lossTotal = mission_GetCounter_40B390(15) + counter40;
    mission_SetFriendlySaves_40B4FC(6 - lossTotal);
    return 0;
}

int __cdecl game_Level4_Tick_4E0C9C(float dt)
{
    (void)dt;
    if (mission_GetCounter_40B390(16) >= 3)
    {
        mission_SignalMissionFailed_40B4AD();
    }
    if (mission_GetCounter_40B390(15) >= 3)
    {
        mission_SignalMissionFailed_40B4AD();
    }
    if (mission_GetCounter_40B390(28) >= 1 && game_Level4_YachtsClear_653AA8 == 1)
    {
        mission_SignalMissionComplete_40B4CC();
        mission_SetSecondaryFlagBit_40B426(1);
        mission_SetSecondaryFlagBit_40B426(2);
    }
    if (mission_GetGameSystemFlag_40B312(12) == 1
        && mission_GetGameSystemFlag_40B312(32) == 1
        && !game_Level4_Squadron128CueLatch_653AA0)
    {
        game_Level4_Squadron128CueLatch_653AA0 = 1;
        mission_PlaySpeechCueDelayed_40BB5D(CUE_IT_S_THE_128TH_WATCH_OUT_FOR_49, 2.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THAT_S_ENOUGH_DACK_323, 0.5f);
    }
    if (mission_GetCounter_40B390(29) >= 3 && mission_GetCounter_40B390(30) >= 3 && !game_Level4_ClearCueLatch_653A94)
    {
        game_Level4_ClearCueLatch_653A94 = 1;
        mission_PlaySpeechCue_40BB46(CUE_THANKS_ROGUE_GROUP_I_M_CLEAR_7);
    }
    if (mission_GetGameSystemFlag_40B312(26) == 1 && !game_Level4_FailLatch_653AAC)
    {
        game_Level4_FailLatch_653AAC = 1;
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCue_40BB46(CUE_ROGUE_LEADER_WE_DON_T_WANT_TO_12);
    }
    if (!mission_GetGameSystemFlag_40B312(12) && mission_GetCounter_40B390(31) == 1 && game_Level4_Phase1Armed_653A98 == 1)
    {
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_WHERE_S_OUR_COVER_11, 1.0f);
        mission_RegisterTimer_40B557(game_Level4_ArmPhase2_4E10C9, 5.0f);
        game_Level4_Phase1Armed_653A98 = 0;
    }
    if (!mission_GetGameSystemFlag_40B312(12) && mission_GetCounter_40B390(31) == 2 && game_Level4_Phase2Armed_653AA4 == 1)
    {
        game_Level4_Phase2Armed_653AA4 = 0;
        mission_RegisterTimer_40B557(game_Level4_DamageYWingUno_4E10E7, 2.0f);
    }
    if (!mission_GetGameSystemFlag_40B312(12) && mission_GetCounter_40B390(31) == 3 && !game_Level4_DosHitLatch_653AB0)
    {
        game_Level4_DosHitLatch_653AB0 = 1;
        mission_RegisterTimer_40B557(game_Level4_DamageYWingDos_4E10FE, 2.0f);
    }
    if (!mission_GetGameSystemFlag_40B312(12) && mission_GetCounter_40B390(31) == 5 && !game_Level4_TresHitLatch_653A9C)
    {
        game_Level4_TresHitLatch_653A9C = 1;
        mission_RegisterTimer_40B557(game_Level4_DamageYWingTres_4E1115, 2.0f);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Dialogue cues.                                                      */
/* ------------------------------------------------------------------ */

void __cdecl game_Level4_CueOneDown_4E0ED1(void)
{
    mission_PlaySpeechCue_40BB46(CUE_ONE_DOWN_LET_S_KEEP_UP_THE_GOOD_10);
}

void __cdecl game_Level4_CueWheresCover_4E0EE0(void)
{
    if (mission_GetCounter_40B390(30) < 3)
    {
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_WHERE_S_OUR_COVER_11, 1.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_VE_GOT_TO_DESTROY_THOSE_673, 0.0f);
    }
    else
    {
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_WHERE_S_OUR_COVER_11, 1.0f);
    }
}

void __cdecl game_Level4_CueNeedYWings_4E0F23(void)
{
    if (mission_GetCounter_40B390(30) < 3)
    {
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_CAN_T_STOP_THE_IMPERIALS_51, 0.5f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_VE_GOT_TO_DESTROY_THOSE_673, 0.0f);
    }
    else
    {
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_CAN_T_STOP_THE_IMPERIALS_51, 0.5f);
    }
}

void __cdecl game_Level4_CueGoldSquadronLost_4E0F66(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_GOLD_SQUADRON_S_BEEN_DESTROYED_I_52, 1.0f);
}

void __cdecl game_Level4_CueGoodWork_4E0F7A(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_GOOD_WORK_40, 0.75f);
}

void __cdecl game_Level4_CueNiceShot_4E0F8E(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_NICE_SHOT_39, 1.0f);
}

/* ------------------------------------------------------------------ */
/*  Wedge/128th cutscene.                                               */
/* ------------------------------------------------------------------ */

void __cdecl game_Level4_WedgeCutscene_4E0FA2(void)
{
    mission_SetCutsceneCamera_40B57A(CUT_CAMERA_609378);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_LUKE_THIS_IS_WEDGE_I_M_ON_THE_568, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THEY_RE_THE_BEST_OF_THE_BEST_48, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_CUT_THE_CHATTER_WEDGE_HOLD_EM_OFF_322, 0.0f);
    mission_RegisterTimer_40B557(game_Level4_SwitchYWingPaths_4E1018, 2.0f);
    mission_RegisterTimer_40B557(game_Level4_KillCutsceneTies_4E1053, 7.0f);
    mission_QueueEventSong_40BBAA(3u);
    mission_SetGameSystemFlag_40B2A3(111, 1);
}

void __cdecl game_Level4_SwitchYWingPaths_4E1018(void)
{
    mission_SwitchBoxSplinePath_40B78A(Y_WING_UNO_609398, Y_WING_INTERCITY_609384);
    mission_SwitchBoxSplinePath_40B78A(Y_WING_DOS_6093B8, Y_WING_INTERCITY_6093A4);
    mission_SwitchBoxSplinePath_40B78A(Y_WING_TRES_6093D8, Y_WING_INTERCITY_6093C4);
}

void __cdecl game_Level4_KillCutsceneTies_4E1053(void)
{
    mission_DamageBox_40B94E(CUT_TIE_INT1_6093E4, 2);
    mission_DamageBox_40B94E(CUT_TIE_INT2_6093F4, 2);
}

/* ------------------------------------------------------------------ */
/*  Yachts clear / bonus cues / counter-31 phase machine.               */
/* ------------------------------------------------------------------ */

void __cdecl game_Level4_OnYachtsClear_4E1076(void)
{
    game_Level4_YachtsClear_653AA8 = 1;
    mission_PlaySpeechCueDelayed_40BB5D(CUE_NICE_SHOT_39, 2.0f);
    mission_SetSecondaryFlagBit_40B426(3);
}

void __cdecl game_Level4_CueBombsUpgrade_4E109E(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_GOOD_JOB_YOU_CAPTURED_SOME_50, 2.0f);
}

void __cdecl game_Level4_CueAccelerate_4E10B2(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ACCELERATE_TO_ATTACK_SPEED_254, 1.0f);
}

void __cdecl game_Level4_ArmPhase2_4E10C9(void)
{
    game_Level4_Phase2Armed_653AA4 = 1;
}

void __cdecl game_Level4_ArmPhase1_4E10D8(void)
{
    game_Level4_Phase1Armed_653A98 = 1;
}

void __cdecl game_Level4_DamageYWingUno_4E10E7(void)
{
    mission_DamageBox_40B94E(Y_WING_UNO_609404, 211);
}

void __cdecl game_Level4_DamageYWingDos_4E10FE(void)
{
    mission_DamageBox_40B94E(Y_WING_DOS_609410, 211);
}

void __cdecl game_Level4_DamageYWingTres_4E1115(void)
{
    mission_DamageBox_40B94E(Y_WING_TRES_60941C, 211);
}
