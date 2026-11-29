/**
 * @file game_level12.c
 * @brief Level 12 (Chandrila) mission script.
 *
 * Faithful port of the 17 game_Level12_* functions of the level-12 object file. The
 * lifecycle quartet (Initialize/Restart/Finalize/Tick) plus 13
 * mission-event callbacks (registered via mission_RegisterCondition_40B526
 * / mission_RegisterTimer_40B557 from game_Level12_Initialize_4E3910)
 * drive the armored-train escort dialogue, the inter-city AT-ST cutscene
 * sequence (city segment -> AT-ST phase -> city phase 2), and the
 * train-proximity music crossfade helper.
 *
 * Original source file: the level-12 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#include "game/game_level12.h"
#include "internal/game_level12_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level12_Initialize_4E3910(void)
{
    game_Level12_TrainMusicTimer_653B48 = 0.0f;
    game_Level12_TrainMusicLatch_653B50 = 0;
    game_Level12_CityTickEnabled_653B4C = 1;
    mission_SetTieLaserTurnRate_40BB39(7.5f);
    mission_RegisterCondition_40B526(game_Level12_CueTrainAttacked_4E3B2C, 0xBu, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level12_CueTrainDamaged_4E3B5E, 0, 0, 0xAu, 2);
    mission_RegisterCondition_40B526(game_Level12_ArmCitySegment_4E3B81, 0x3Du, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level12_OnTrainReachedDest_4E3C92, 0x61u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level12_CueInboundFighters_4E3C6F, 0xCu, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level12_ArmCityPhase2_4E3C2D, 0, 0, 0x20u, 1);
    mission_RegisterCondition_40B526(game_Level12_ArmAtStPhase_4E3BE8, 0, 0, 0x28u, 3);
    mission_RegisterCondition_40B526(game_Level12_CueEnemyFighters_4E3CB7, 0x4Du, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level12_CueBombsUpgrade_4E3CDA, 0x5Cu, 1, 0, 0);
    return 0;
}

int __cdecl game_Level12_Restart_4E39FF(void)
{
    return 0;
}

int __cdecl game_Level12_Finalize_4E3A06(void)
{
    int counter10;

    counter10 = mission_GetCounter_40B390(10);
    mission_SetFriendlySaves_40B4FC(4 - counter10);
    return 0;
}

int __cdecl game_Level12_Tick_4E3A2E(float dt)
{
    if (mission_GetGameSystemFlag_40B312(81) == 1)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_MISSION_IS_A_93, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_LOST_GOOD_PEOPLE_TODAY_RETURN_331, 0.0f);
    }
    if (mission_GetCounter_40B390(20) >= 7)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_MISSION_IS_A_93, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_LOST_GOOD_PEOPLE_TODAY_RETURN_331, 0.0f);
    }
    if (mission_GetCounter_40B390(31) >= 3)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_MISSION_IS_A_93, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_LOST_GOOD_PEOPLE_TODAY_RETURN_331, 0.0f);
    }
    if (mission_GetCounter_40B390(10) >= 4)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_REBEL_SCUM_THIS_IS_MOFF_SEERDON_464, 0.0f);
    }
    if (mission_GetCounter_40B390(32) >= 1
        && mission_GetCounter_40B390(30) >= 3
        && mission_GetGameSystemFlag_40B312(97) == 1)
    {
        mission_SignalMissionComplete_40B4CC();
    }
    if (game_Level12_CityTickEnabled_653B4C)
    {
        game_Level12_UpdateTrainProximityMusic_4E3CEE(dt);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Train-escort dialogue.                                             */
/* ------------------------------------------------------------------ */

void __cdecl game_Level12_CueTrainAttacked_4E3B2C(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_COMMANDER_THE_TRAIN_IS_UNDER_55, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_COPY_282, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_MORE_FIGHTERS_INBOUND_ON_ONE_191, 1.5f);
}

void __cdecl game_Level12_CueTrainDamaged_4E3B5E(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THE_HOVERTRAIN_LOOKS_REAL_BAD_56, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_COPY_282, 0.2f);
}

/* ------------------------------------------------------------------ */
/*  City / AT-ST cutscene sequence.                                    */
/* ------------------------------------------------------------------ */

void __cdecl game_Level12_ArmCitySegment_4E3B81(void)
{
    mission_RegisterTimer_40B557(game_Level12_OnCitySegment_4E3B98, 1.5f);
}

void __cdecl game_Level12_OnCitySegment_4E3B98(void)
{
    mission_SetCutsceneCamera_40B57A(CITY_CAM_01_60967C);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_REBEL_SCUM_THIS_IS_MOFF_SEERDON_465, 0.0f);
    mission_QueueEventSong_40BBAA(4u);
    mission_SetGameSystemFlag_40B2A3(120, 1);
    game_Level12_CityTickEnabled_653B4C = 0;
    mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_609688, 0);
}

void __cdecl game_Level12_ArmAtStPhase_4E3BE8(void)
{
    mission_RegisterTimer_40B557(game_Level12_OnAtStPhase_4E3BFF, 1.5f);
}

void __cdecl game_Level12_OnAtStPhase_4E3BFF(void)
{
    mission_SetCutsceneCamera_40B57A(CAMERA_AT_ST_6096A0);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_GP14O11_714, 5.0f);
    mission_QueueEventSong_40BBAA(3u);
}

void __cdecl game_Level12_ArmCityPhase2_4E3C2D(void)
{
    mission_RegisterTimer_40B557(game_Level12_OnCityPhase2_4E3C44, 0.2f);
}

void __cdecl game_Level12_OnCityPhase2_4E3C44(void)
{
    mission_SetCutsceneCamera_40B57A(CITY_CAM_02_6096B0);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_COMMANDER_WE_HAVE_TIE_BOMBERS_AND_677, 0.0f);
    mission_QueueEventSong_40BBAA(4u);
}

/* ------------------------------------------------------------------ */
/*  Train arrival / fighters / bonus.                                  */
/* ------------------------------------------------------------------ */

void __cdecl game_Level12_CueInboundFighters_4E3C6F(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_INBOUND_FIGHTERS_AT_TEN_THIRTEEN_486, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_COPY_598, 0.0f);
}

void __cdecl game_Level12_OnTrainReachedDest_4E3C92(void)
{
    mission_RequestBoxSpeedChange_40B665(TRAIN_ENGINE_6096BC, 0.0f, 0, 2.0f);
    mission_SetSecondaryFlagBit_40B426(1);
}

void __cdecl game_Level12_CueEnemyFighters_4E3CB7(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ENEMY_FIGHTERS_AT_MARK_TWO_171, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_M_ON_IT_283, 0.0f);
}

void __cdecl game_Level12_CueBombsUpgrade_4E3CDA(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_SIR_WE_VE_FOUND_SOME_ADVANCED_662, 0.0f);
}

void __cdecl game_Level12_UpdateTrainProximityMusic_4E3CEE(float dt)
{
    float distance;

    if (mission_GetCounter_40B390(120))
    {
        if (mission_GetCounter_40B390(121))
        {
            distance = (float)mission_GetDistanceBoxToPlayer_40B596(TRAIN_ENGINE_6096EC);
        }
        else
        {
            distance = (float)mission_GetDistanceBoxToPlayer_40B596(TRAIN_CARGO_01_6096DC);
        }
    }
    else
    {
        distance = (float)mission_GetDistanceBoxToPlayer_40B596(TRAIN_CARGO_02_6096CC);
    }

    if (distance >= 20.0f)
    {
        if (game_Level12_TrainMusicLatch_653B50)
        {
            game_Level12_TrainMusicTimer_653B48 -= dt;
            if (!(game_Level12_TrainMusicTimer_653B48 > 0.0f)) /* fires on NaN too (fcomp; test ah,41h at 0x4E3DA4) */
            {
                game_Level12_TrainMusicLatch_653B50 = 0;
                mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_609714, 0);
            }
        }
    }
    else
    {
        if (!game_Level12_TrainMusicLatch_653B50)
        {
            game_Level12_TrainMusicLatch_653B50 = 1;
            mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_6096FC, 1);
        }
        game_Level12_TrainMusicTimer_653B48 = 10.0f;
    }
}
