/**
 * @file game_level5.c
 * @brief Level 5 (Jade Moon) mission script.
 *
 * Lifecycle hooks (Initialize/Restart/Finalize/Tick, row 5 of the level
 * table aiSys_LevelFunctions_5E8738) plus the condition callbacks
 * registered by game_Level5_Initialize_4E1130: the shield-generator
 * cutscene (Camera1, dialogue, MUSICRNG_LevelDefaults, 10 s timer ->
 * game_Level5_OnCutsceneEnd_4E1515), the troop-loss and Kasan dialogue
 * and the bonus cues. The Tick resolves failure (counter 2 >= 4) and
 * completion (counter 4 >= 9).
 *
 * Original source: the Level5 object file of the game module (its source file name is not known).
 */

#include "game/game_level5.h"
#include "internal/game_level5_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level5_Initialize_4E1130(void)
{
    game_Level5_FailLatch_653AB8 = 0;
    game_Level5_CompleteLatch_653AB4 = 0;
    mission_RegisterCondition_40B526(game_Level5_OnShieldGeneratorDown_4E12F8, 0x23u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level5_CueWheresCoverA_4E13E1, 0, 0, 2u, 1);
    mission_RegisterCondition_40B526(game_Level5_CueWheresCoverB_4E13F0, 0, 0, 2u, 2);
    mission_RegisterCondition_40B526(game_Level5_CueNotWorking_4E1404, 0, 0, 2u, 3);
    mission_RegisterCondition_40B526(game_Level5_CueGoodShooting_4E141B, 0x20u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level5_CueShieldGeneratorTarget_4E1432, 4u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level5_CueKasanTrapDialogue_4E1481, 2u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level5_CueShieldBlocking_4E14C5, 0x28u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level5_CueShieldUpgrade_4E14E7, 0x1Fu, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level5_CueStayLow_4E14FE, 0x33u, 1, 0, 0);
    return 0;
}

int __cdecl game_Level5_Restart_4E121D(void)
{
    return 0;
}

int __cdecl game_Level5_Finalize_4E1224(void)
{
    int counter40;
    int lostTotal;

    counter40 = mission_GetCounter_40B390(40);
    lostTotal = mission_GetCounter_40B390(2) + counter40;
    mission_SetFriendlySaves_40B4FC(7 - lostTotal);
    return 0;
}

int __cdecl game_Level5_Tick_4E125C(float dt)
{
    (void)dt;
    if (mission_GetCounter_40B390(2) >= 4 && !game_Level5_FailLatch_653AB8)
    {
        game_Level5_FailLatch_653AB8 = 1;
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_WE_NEED_AIR_COVER_17, 1.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THEY_RE_GONE_221, 1.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_LOST_GOOD_PEOPLE_TODAY_RETURN_331, 0.5f);
    }
    if (mission_GetCounter_40B390(4) >= 9 && !game_Level5_CompleteLatch_653AB4)
    {
        game_Level5_CompleteLatch_653AB4 = 1;
        mission_SignalMissionComplete_40B4CC();
        mission_SetSecondaryFlagBit_40B426(1);
        mission_SetSecondaryFlagBit_40B426(3);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Shield-generator takedown cutscene.                                 */
/* ------------------------------------------------------------------ */

void __cdecl game_Level5_OnShieldGeneratorDown_4E12F8(void)
{
    mission_SetGameSystemFlag_40B2A3(50, 1);
    mission_SetSecondaryFlagBit_40B426(2);
    mission_SetCutsceneCamera_40B57A(CAMERA1_609428);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THE_BASE_SHIELD_IS_DOWN_WE_RE_14, 1.5f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_DID_SKYWALKER_MAKE_THAT_SHOT_15, 1.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_327, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_HEY_I_THOUGHT_I_WAS_THE_BEST_574, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_LU21I16_328, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_SKM21I17_220, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_OKAY_ROGUES_WE_RE_NOT_DONE_HERE_329, 1.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_MAKE_SURE_TO_DESTROY_ALL_IMPERIAL_675, 8.0f);
    mission_SetGameSystemFlag_40B2A3(110, 1);
    mission_QueueEventSong_40BBAA(0u);
    mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELDEFAULTS_609430, 0);
    mission_SetByteRegReturnPrev_40B3A9(0, 0);
    mission_RegisterTimer_40B557(game_Level5_OnCutsceneEnd_4E1515, 10.0f);
}

void __cdecl game_Level5_OnCutsceneEnd_4E1515(void)
{
    mission_SetByteRegReturnPrev_40B3A9(0, 1u);
}

/* ------------------------------------------------------------------ */
/*  Dialogue cues.                                                      */
/* ------------------------------------------------------------------ */

void __cdecl game_Level5_CueWheresCoverA_4E13E1(void)
{
    mission_PlaySpeechCue_40BB46(CUE_ROGUE_SQUADRON_WHERE_S_OUR_COVER_11);
}

void __cdecl game_Level5_CueWheresCoverB_4E13F0(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_WHERE_S_OUR_COVER_11, 1.0f);
}

void __cdecl game_Level5_CueNotWorking_4E1404(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THIS_ISN_T_GONNA_WORK_349, 1.0f);
}

void __cdecl game_Level5_CueGoodShooting_4E141B(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_GOOD_SHOOTING_175, 1.0f);
}

void __cdecl game_Level5_CueShieldGeneratorTarget_4E1432(void)
{
    if (mission_GetGameSystemFlag_40B312(40) == 1 && !mission_GetGameSystemFlag_40B312(35))
    {
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THERE_S_THE_SHIELD_GENERATOR_NOT_219, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THE_ANGLE_S_IMPOSSIBLE_571, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_I_LL_HANDLE_IT_WEDGE_326, 0.0f);
    }
}

void __cdecl game_Level5_CueKasanTrapDialogue_4E1481(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_PRIVATE_CHANNEL_SIR_569, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_PRIVATE_CHANNEL_GO_AHEAD_324, 1.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_LUKE_HOW_DO_WE_KNOW_KASAN_ISN_T_570, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_NOT_NOW_WEDGE_325, 0.0f);
}

void __cdecl game_Level5_CueShieldBlocking_4E14C5(void)
{
    if (!mission_GetGameSystemFlag_40B312(35))
    {
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_CAN_T_GET_PAST_THE_BASE_SHIELD_13, 1.0f);
    }
}

void __cdecl game_Level5_CueShieldUpgrade_4E14E7(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_FOUND_SOME_ADVANCED_SHIELD_355, 1.0f);
}

void __cdecl game_Level5_CueStayLow_4E14FE(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_STAY_LOW_TO_AVOID_THAT_MISSILE_676, 1.0f);
}
