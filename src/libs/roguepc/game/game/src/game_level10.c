/**
 * @file game_level10.c
 * @brief Level 10 (Battle Above Taloraan) mission script.
 *
 * Faithful port of the 26 game_Level10_* functions of the level-10 object file. The
 * lifecycle quartet (Initialize/Restart/Finalize/Tick) plus 22 mission-event
 * callbacks (registered via mission_RegisterCondition_40B526 from
 * game_Level10_Initialize_4E2AD0) drive the six independent Tibanna
 * gas-container destruction cues, ambient fire-discipline/civilian-warning
 * dialogue, and the incoming-TIEs / bonus advanced-laser-upgrade cues.
 *
 * Original source file: the level-10 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#include "game/game_level10.h"
#include "internal/game_level10_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level10_Initialize_4E2AD0(void)
{
    mission_SetTieLaserTurnRate_40BB39(7.5f);
    mission_RegisterCondition_40B526(game_Level10_OnGasContainer1_4E2D97, 0, 0, 0x32u, 9);
    mission_RegisterCondition_40B526(game_Level10_OnGasContainer2_4E2DB5, 0, 0, 0x31u, 7);
    mission_RegisterCondition_40B526(game_Level10_OnGasContainer3_4E2DD3, 0, 0, 0x35u, 10);
    mission_RegisterCondition_40B526(game_Level10_OnGasContainer4_4E2DF1, 0, 0, 0x36u, 12);
    mission_RegisterCondition_40B526(game_Level10_OnGasContainer5_4E2E0F, 0, 0, 0x37u, 9);
    mission_RegisterCondition_40B526(game_Level10_OnGasContainer6_4E2E2D, 0, 0, 0x38u, 6);
    mission_RegisterCondition_40B526(game_Level10_CueGoodShooting_4E2E4B, 0, 0, 0x32u, 3);
    mission_RegisterCondition_40B526(game_Level10_CueGoodWork_4E2E5D, 0, 0, 0x37u, 24);
    mission_RegisterCondition_40B526(game_Level10_CueCivilianWarningA_4E2E6F, 0, 0, 0x33u, 4);
    mission_RegisterCondition_40B526(game_Level10_CueCivilianWarningC_4E2EAA, 0, 0, 0x33u, 7);
    mission_RegisterCondition_40B526(game_Level10_CueCivilianWarningB_4E2E98, 0, 0, 0x33u, 1);
    mission_RegisterCondition_40B526(game_Level10_CueTibannaIntro_4E2ECE, 0, 0, 0x28u, 1);
    mission_RegisterCondition_40B526(game_Level10_CueBespinFlavor_4E2EBC, 0, 0, 0x29u, 1);
    mission_RegisterCondition_40B526(game_Level10_CueIncomingTies_4E2EF4, 0, 0, 0x2Du, 1);
    mission_RegisterCondition_40B526(game_Level10_CueImperialActivity_4E2E81, 0, 0, 0x36u, 12);
    mission_RegisterCondition_40B526(game_Level10_CueStickToObjectives_4E2D2B, 0, 0, 0x64u, 1);
    mission_RegisterCondition_40B526(game_Level10_CueCheckFireA_4E2D3D, 0, 0, 0x65u, 1);
    mission_RegisterCondition_40B526(game_Level10_CueCheckFireB_4E2D4F, 0, 0, 0x66u, 1);
    mission_RegisterCondition_40B526(game_Level10_CueGetBackToBase_4E2D61, 0, 0, 0x67u, 1);
    mission_RegisterCondition_40B526(game_Level10_CueWhatAreYouDoing_4E2D73, 0, 0, 0x68u, 1);
    mission_RegisterCondition_40B526(game_Level10_CueCheckFireC_4E2D85, 0, 0, 0x69u, 1);
    mission_RegisterCondition_40B526(game_Level10_CueLaserUpgrade_4E2F1A, 0, 0, 0x74u, 1);
    return 0;
}

int __cdecl game_Level10_Restart_4E2CB2(void)
{
    return 0;
}

int __cdecl game_Level10_Finalize_4E2CB9(void)
{
    int counter115;

    counter115 = mission_GetCounter_40B390(115);
    mission_SetFriendlySaves_40B4FC(1 - counter115);
    return 0;
}

int __cdecl game_Level10_Tick_4E2CE1(float dt)
{
    (void)dt;
    if (mission_GetCounter_40B390(99) >= 6)
    {
        mission_SignalMissionComplete_40B4CC();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_GOOD_JOB_541, 0.0f);
    }
    if (mission_GetCounter_40B390(51) >= 10)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_RETURN_TO_BASE_COMMANDER_85, 0.0f);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Ambient objective / fire-discipline dialogue.                      */
/* ------------------------------------------------------------------ */

void __cdecl game_Level10_CueStickToObjectives_4E2D2B(void)
{
    mission_PlaySpeechCue_40BB46(CUE_STICK_TO_THE_OBJECTIVES_287);
}

void __cdecl game_Level10_CueCheckFireA_4E2D3D(void)
{
    mission_PlaySpeechCue_40BB46(CUE_CHECK_YOUR_FIRE_535);
}

void __cdecl game_Level10_CueCheckFireB_4E2D4F(void)
{
    mission_PlaySpeechCue_40BB46(CUE_CHECK_YOUR_FIRE_170);
}

void __cdecl game_Level10_CueGetBackToBase_4E2D61(void)
{
    mission_PlaySpeechCue_40BB46(CUE_IF_YOU_CAN_T_HANDLE_YOUR_182);
}

void __cdecl game_Level10_CueWhatAreYouDoing_4E2D73(void)
{
    mission_PlaySpeechCue_40BB46(CUE_SKYWALKER_WHAT_ARE_YOU_DOING_196);
}

void __cdecl game_Level10_CueCheckFireC_4E2D85(void)
{
    mission_PlaySpeechCue_40BB46(CUE_CHECK_YOUR_FIRE_170);
}

/* ------------------------------------------------------------------ */
/*  Gas-container destruction cues (each cnt99++).                     */
/* ------------------------------------------------------------------ */

void __cdecl game_Level10_OnGasContainer1_4E2D97(void)
{
    mission_PlaySpeechCue_40BB46(CUE_EXCELLENT_WORK_542);
    mission_AddCounter_40B360(99, 1);
}

void __cdecl game_Level10_OnGasContainer2_4E2DB5(void)
{
    mission_PlaySpeechCue_40BB46(CUE_GOOD_JOB_541);
    mission_AddCounter_40B360(99, 1);
}

void __cdecl game_Level10_OnGasContainer3_4E2DD3(void)
{
    mission_PlaySpeechCue_40BB46(CUE_NICE_JOB_SKYWALKER_I_M_BEGINNING_229);
    mission_AddCounter_40B360(99, 1);
}

void __cdecl game_Level10_OnGasContainer4_4E2DF1(void)
{
    mission_PlaySpeechCue_40BB46(CUE_EXCELLENT_WORK_542);
    mission_AddCounter_40B360(99, 1);
}

void __cdecl game_Level10_OnGasContainer5_4E2E0F(void)
{
    mission_PlaySpeechCue_40BB46(CUE_EXCELLENT_WORK_177);
    mission_AddCounter_40B360(99, 1);
}

void __cdecl game_Level10_OnGasContainer6_4E2E2D(void)
{
    mission_PlaySpeechCue_40BB46(CUE_GOOD_JOB_541);
    mission_AddCounter_40B360(99, 1);
}

/* ------------------------------------------------------------------ */
/*  Praise / civilian-warning / flavor dialogue.                       */
/* ------------------------------------------------------------------ */

void __cdecl game_Level10_CueGoodShooting_4E2E4B(void)
{
    mission_PlaySpeechCue_40BB46(CUE_GOOD_SHOOTING_540);
}

void __cdecl game_Level10_CueGoodWork_4E2E5D(void)
{
    mission_PlaySpeechCue_40BB46(CUE_GOOD_WORK_601);
}

void __cdecl game_Level10_CueCivilianWarningA_4E2E6F(void)
{
    mission_PlaySpeechCue_40BB46(CUE_CHECK_YOUR_FIRE_SKYWALKER_THOSE_236);
}

void __cdecl game_Level10_CueImperialActivity_4E2E81(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THERE_S_A_LOT_OF_IMPERIAL_238, 1.5f);
}

void __cdecl game_Level10_CueCivilianWarningB_4E2E98(void)
{
    mission_PlaySpeechCue_40BB46(CUE_THE_BLUE_ONES_ARE_CIVILIAN_LET_S_359);
}

void __cdecl game_Level10_CueCivilianWarningC_4E2EAA(void)
{
    mission_PlaySpeechCue_40BB46(CUE_SKYWALKER_WHAT_ARE_YOU_DOING_196);
}

void __cdecl game_Level10_CueBespinFlavor_4E2EBC(void)
{
    mission_PlaySpeechCue_40BB46(CUE_THIS_REMINDS_ME_OF_BESPIN_MY_234);
}

void __cdecl game_Level10_CueTibannaIntro_4E2ECE(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_M_HAVING_TROUBLE_WITH_MY_580, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_IT_S_THE_TIBANNA_GAS_CALIBRATE_TO_235, 0.5f);
}

void __cdecl game_Level10_CueIncomingTies_4E2EF4(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_INCOMING_TIES_582, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_STANDARD_IMPERIAL_SWARM_MANEUVER_237, 0.5f);
}

/* ------------------------------------------------------------------ */
/*  Bonus cue.                                                          */
/* ------------------------------------------------------------------ */

void __cdecl game_Level10_CueLaserUpgrade_4E2F1A(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_HERE_S_SOMETHING_ADVANCED_LASERS_345, 0.0f);
}
