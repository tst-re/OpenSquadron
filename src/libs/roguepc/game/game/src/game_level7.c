/**
 * @file game_level7.c
 * @brief Level 7 (Kile II) mission script.
 *
 * Lifecycle hooks only (Initialize/Restart/Finalize/Tick, row 7 of the
 * level table aiSys_LevelFunctions_5E8738); no callbacks are registered.
 * The Tick drives the objective flag/counter machine, its five one-shot
 * cutscenes (cam_2, cam_1, cam_1c, Camera_Shuttle_01, Wedge_Cam_1) and
 * the mission result.
 *
 * Original source: the Level7 object file of the game module (its source file name is not known).
 */

#include "game/game_level7.h"
#include "internal/game_level7_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level7_Initialize_4E17D0(void)
{
    game_Level7_Cam1CutLatch_653AC8 = 0;
    game_Level7_Cam1cCutLatch_653AC0 = 0;
    game_Level7_Cam2CutLatch_653ACC = 0;
    game_Level7_ShuttleCutLatch_653ABC = 0;
    game_Level7_WedgeCutLatch_653AC4 = 0;
    mission_SetTieLaserTurnRate_40BB39(7.5f);
    return 0;
}

int __cdecl game_Level7_Restart_4E1816(void)
{
    return 0;
}

int __cdecl game_Level7_Finalize_4E181D(void)
{
    int counter128;
    int doubleCount;

    counter128 = mission_GetCounter_40B390(128);
    doubleCount = mission_GetCounter_40B390(128) + counter128;
    mission_SetFriendlySaves_40B4FC(-doubleCount);
    return 0;
}

int __cdecl game_Level7_Tick_4E1858(float dt)
{
    (void)dt;
    if (mission_GetGameSystemFlag_40B312(97) == 1
        && !mission_GetGameSystemFlag_40B312(98)
        && !mission_GetGameSystemFlag_40B312(99)
        && !game_Level7_Cam2CutLatch_653ACC)
    {
        game_Level7_Cam2CutLatch_653ACC = 1;
        mission_SetCutsceneCamera_40B57A(CAM_2_609460);
        mission_SetGameSystemFlag_40B2A3(61, 1);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THERE_S_THAT_SENSOR_ARRAY_138, 0.5f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_I_COPY_282, 0.5f);
    }
    if (!mission_GetGameSystemFlag_40B312(97)
        && mission_GetGameSystemFlag_40B312(98) == 1
        && !mission_GetGameSystemFlag_40B312(99)
        && !game_Level7_Cam1CutLatch_653AC8)
    {
        game_Level7_Cam1CutLatch_653AC8 = 1;
        mission_SetCutsceneCamera_40B57A(CAM_1_609468);
        mission_SetGameSystemFlag_40B2A3(64, 1);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THERE_S_THE_KILE_II_SPACEPORT_678, 0.5f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THERE_S_ONE_OF_THE_GARRISONS_139, 3.0f);
    }
    if (!mission_GetGameSystemFlag_40B312(97)
        && !mission_GetGameSystemFlag_40B312(98)
        && mission_GetGameSystemFlag_40B312(99) == 1
        && !game_Level7_Cam1cCutLatch_653AC0)
    {
        game_Level7_Cam1cCutLatch_653AC0 = 1;
        mission_SetCutsceneCamera_40B57A(CAM_1C_609470);
        mission_SetGameSystemFlag_40B2A3(67, 1);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THERE_S_THE_KILE_II_SPACEPORT_678, 0.5f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THERE_S_THAT_SENSOR_ARRAY_138, 3.0f);
    }
    if (mission_GetCounter_40B390(20) >= 21 && !mission_GetGameSystemFlag_40B312(97))
    {
        mission_SetGameSystemFlag_40B2A3(97, 1);
        mission_AddCounter_40B360(99, 1);
        mission_SetSecondaryFlagBit_40B426(2);
        mission_SetGameSystemFlag_40B2A3(120, 1);
    }
    if (mission_GetCounter_40B390(30) >= 10 && !mission_GetGameSystemFlag_40B312(98))
    {
        mission_SetGameSystemFlag_40B2A3(98, 1);
        mission_AddCounter_40B360(99, 1);
        mission_SetSecondaryFlagBit_40B426(1);
        mission_SetGameSystemFlag_40B2A3(121, 1);
    }
    if (mission_GetCounter_40B390(40) >= 6 && !mission_GetGameSystemFlag_40B312(99))
    {
        mission_SetGameSystemFlag_40B2A3(99, 1);
        mission_AddCounter_40B360(99, 1);
        mission_SetSecondaryFlagBit_40B426(3);
        mission_SetGameSystemFlag_40B2A3(122, 1);
    }
    if (mission_GetCounter_40B390(40) >= 6
        && mission_GetCounter_40B390(30) >= 10
        && !mission_GetGameSystemFlag_40B312(106)
        && !game_Level7_ShuttleCutLatch_653ABC)
    {
        game_Level7_ShuttleCutLatch_653ABC = 1;
        mission_SetGameSystemFlag_40B2A3(41, 1);
        mission_SetCutsceneCamera_40B57A(CAMERA_SHUTTLE_01_609478);
        mission_QueueEventSong_40BBAA(3u);
    }
    if (mission_GetCounter_40B390(20) == 19
        && mission_GetGameSystemFlag_40B312(98) == 1
        && mission_GetGameSystemFlag_40B312(99) == 1
        && !game_Level7_WedgeCutLatch_653AC4)
    {
        game_Level7_WedgeCutLatch_653AC4 = 1;
        mission_SetGameSystemFlag_40B2A3(50, 1);
        mission_SetCutsceneCamera_40B57A(WEDGE_CAM_1_60948C);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_LUKE_IT_S_AN_AMBUSH_I_DON_T_KNOW_573, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_GET_OUT_OF_THERE_WEDGE_HOBBIE_341, 0.5f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WEDGE_MADE_IT_BUT_HE_S_GOING_TO_137, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_INCREASE_SPEED_FULL_THROTTLE_259, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_HOLD_ON_WEDGE_342, 0.5f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_OKAY_ROGUES_WE_RE_NOT_DONE_HERE_329, 0.5f);
    }
    if (mission_GetGameSystemFlag_40B312(97) == 1
        && mission_GetCounter_40B390(30) == 8
        && mission_GetGameSystemFlag_40B312(99) == 1
        && !game_Level7_WedgeCutLatch_653AC4)
    {
        game_Level7_WedgeCutLatch_653AC4 = 1;
        mission_SetGameSystemFlag_40B2A3(50, 1);
        mission_SetCutsceneCamera_40B57A(WEDGE_CAM_1_609498);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_LUKE_IT_S_AN_AMBUSH_I_DON_T_KNOW_573, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_GET_OUT_OF_THERE_WEDGE_HOBBIE_341, 0.5f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WEDGE_MADE_IT_BUT_HE_S_GOING_TO_137, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_INCREASE_SPEED_FULL_THROTTLE_259, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_HOLD_ON_WEDGE_342, 0.5f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_OKAY_ROGUES_WE_RE_NOT_DONE_HERE_329, 0.5f);
    }
    if (mission_GetGameSystemFlag_40B312(97) == 1
        && mission_GetGameSystemFlag_40B312(98) == 1
        && mission_GetCounter_40B390(40) == 4
        && !game_Level7_WedgeCutLatch_653AC4)
    {
        game_Level7_WedgeCutLatch_653AC4 = 1;
        mission_SetGameSystemFlag_40B2A3(50, 1);
        mission_SetCutsceneCamera_40B57A(WEDGE_CAM_1_6094A4);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_LUKE_IT_S_AN_AMBUSH_I_DON_T_KNOW_573, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_GET_OUT_OF_THERE_WEDGE_HOBBIE_341, 0.5f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WEDGE_MADE_IT_BUT_HE_S_GOING_TO_137, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_INCREASE_SPEED_FULL_THROTTLE_259, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_HOLD_ON_WEDGE_342, 0.5f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_OKAY_ROGUES_WE_RE_NOT_DONE_HERE_329, 0.5f);
    }
    if (mission_GetCounter_40B390(99) >= 3)
        mission_SignalMissionComplete_40B4CC();
    return 0;
}
