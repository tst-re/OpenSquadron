/**
 * @file game_level8.c
 * @brief Level 8 (Rescue on Kessel) mission script.
 *
 * Lifecycle hooks (Initialize/Restart/Finalize/Tick, row 8 of the level
 * table aiSys_LevelFunctions_5E8738), four condition callbacks registered
 * by game_Level8_Initialize_4E1D90 (train dialogue, train slow-down) and
 * the two helpers that run the cargo-proximity music switch
 * (game_Level8_ResetTrainMusicState_4E2119,
 * game_Level8_UpdateTrainProximityMusic_4E2132, called from the Tick).
 *
 * Original source: the Level8 object file of the game module (its source file name is not known).
 */

#include "game/game_level8.h"
#include "internal/game_level8_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level8_Initialize_4E1D90(void)
{
    game_Level8_TrainNearLatch_653AD4 = 0;
    game_Level8_ConvoyNearLatch_653AD0 = 0;
    game_Level8_FailLatch_653AE0 = 0;
    game_Level8_CompleteLatch_653AE8 = 0;
    game_Level8_TrainMusicState_653AE4 = 0;
    game_Level8_TrainMusicArmed_653AD8 = 0;
    game_Level8_TrainMusicTimer_653ADC = 0.0f;
    mission_RegisterCondition_40B526(game_Level8_CueAmbientChatter_4E20A7, 0xAu, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level8_CueWatchFighters_4E20B9, 0xCu, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level8_CueTrainEscaping_4E20CB, 0xEu, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level8_CueTrainSlowing_4E20DD, 0, 0, 5u, 2);
    mission_SetClearPrimaryFlagBit_40B3CE(1, 1);
    game_Level8_ResetTrainMusicState_4E2119();
    return 0;
}

int __cdecl game_Level8_Restart_4E1E42(void)
{
    game_Level8_TrainMusicTimer_653ADC = 0.0f;
    game_Level8_TrainMusicState_653AE4 = 0;
    mission_TriggerMusicLeave_40BB95(MUSICRNG_LEVELSETTINGS_6094B0, 0);
    return 0;
}

int __cdecl game_Level8_Finalize_4E1E70(void)
{
    int counter6;

    counter6 = mission_GetCounter_40B390(6);
    mission_SetFriendlySaves_40B4FC(6 - counter6);
    return 0;
}

int __cdecl game_Level8_Tick_4E1E98(float dt)
{
    /* x87 fcomp + test ah,41h: "<= or unordered" -- a NaN distance passes. */
    if (!(mission_GetDistanceBoxToPlayer_40B596(TRAIN_1_ENGINE_6094C8) > 15.0f) && !game_Level8_TrainNearLatch_653AD4)
    {
        game_Level8_TrainNearLatch_653AD4 = 1;
        mission_SetGameSystemFlag_40B2A3(8, 1);
        mission_SetClearPrimaryFlagBit_40B3CE(0, 1);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THERE_IT_IS_ROGUE_GROUP_USE_YOUR_346, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_LUKE_I_JUST_DID_A_LONG_RANGE_SCAN_614, 2.0f);
        game_Level8_TrainMusicArmed_653AD8 = 1;
    }
    if (!(mission_GetDistanceBoxToPlayer_40B596(IMP_TRANS2_6094D8) > 10.0f) && !game_Level8_ConvoyNearLatch_653AD0)
    {
        game_Level8_ConvoyNearLatch_653AD0 = 1;
        mission_SetGameSystemFlag_40B2A3(6, 1);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_LL_TAKE_OUT_THE_CONVOY_344, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_I_I_DON_T_UNDERSTAND_IT_I_M_NOT_613, 2.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THAT_S_NOT_THEM_FOLLOW_THE_226, 0.0f);
    }
    if (mission_GetGameSystemFlag_40B312(5) == 1 && !game_Level8_FailLatch_653AE0)
    {
        game_Level8_FailLatch_653AE0 = 1;
        mission_SignalMissionFailed_40B4AD();
        mission_SetCutsceneCamera_40B57A(CAMERA1_6094E4);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_BAD_NEWS_ROGUE_LEADER_IMPERIAL_615, 0.0f);
        mission_RequestBoxSpeedChange_40B665(TRAIN_1_ENGINE_6094EC, 0.05f, 0, 5.0f);
        mission_QueueEventSong_40BBAA(6u);
    }
    if (mission_GetCounter_40B390(3) == 1 && !game_Level8_FailLatch_653AE0)
    {
        game_Level8_FailLatch_653AE0 = 1;
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WEDGE_351, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ABORT_MISSION_253, 2.0f);
    }
    if (mission_GetCounter_40B390(5) == 7 && !game_Level8_CompleteLatch_653AE8)
    {
        game_Level8_CompleteLatch_653AE8 = 1;
        mission_SignalMissionComplete_40B4CC();
        mission_SetSecondaryFlagBit_40B426(1);
        mission_SetSecondaryFlagBit_40B426(2);
        mission_RequestBoxSpeedChange_40B665(TRAIN_1_ENGINE_6094FC, 0.025f, 0, 5.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THAT_WAS_CLOSE_286, 1.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_THIS_IS_GENERAL_631, 0.0f);
    }
    game_Level8_UpdateTrainProximityMusic_4E2132(dt);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Dialogue.                                                          */
/* ------------------------------------------------------------------ */

void __cdecl game_Level8_CueAmbientChatter_4E20A7(void)
{
    mission_PlaySpeechCue_40BB46(CUE_263);
}

void __cdecl game_Level8_CueWatchFighters_4E20B9(void)
{
    mission_PlaySpeechCue_40BB46(CUE_WATCH_FOR_ENEMY_FIGHTERS_204);
}

void __cdecl game_Level8_CueTrainEscaping_4E20CB(void)
{
    mission_PlaySpeechCue_40BB46(CUE_LUKE_WE_RE_NOT_GOING_TO_MAKE_IT_228);
}

void __cdecl game_Level8_CueTrainSlowing_4E20DD(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_R2_01_620, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THANKS_ARTOO_THE_TRAIN_IS_SLOWING_348, 0.0f);
    mission_RequestBoxSpeedChange_40B665(TRAIN_1_ENGINE_60950C, 0.5f, 0, 5.0f);
}

/* ------------------------------------------------------------------ */
/*  Proximity-music helpers.                                           */
/* ------------------------------------------------------------------ */

void __cdecl game_Level8_ResetTrainMusicState_4E2119(void)
{
    game_Level8_TrainMusicState_653AE4 = 0;
    game_Level8_TrainMusicArmed_653AD8 = 0;
}

void __cdecl game_Level8_UpdateTrainProximityMusic_4E2132(float dt)
{
    if (game_Level8_TrainMusicArmed_653AD8)
    {
        if (mission_GetDistanceBoxToPlayer_40B596(TRAIN_4_CARGO_60951C) >= 17.0f)
        {
            if (game_Level8_TrainMusicState_653AE4)
            {
                game_Level8_TrainMusicTimer_653ADC -= dt;
                /* fires on <= 0 and on NaN (0x4E21A6: fcomp; test ah,41h) */
                if (!(game_Level8_TrainMusicTimer_653ADC > 0.0f))
                {
                    game_Level8_TrainMusicState_653AE4 = 0;
                    mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_609544, 0);
                }
            }
        }
        else
        {
            if (!game_Level8_TrainMusicState_653AE4)
            {
                game_Level8_TrainMusicState_653AE4 = 1;
                mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_60952C, 1);
            }
            game_Level8_TrainMusicTimer_653ADC = 5.0f;
        }
    }
}
