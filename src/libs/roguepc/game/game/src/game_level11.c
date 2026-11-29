/**
 * @file game_level11.c
 * @brief Level 11 (Fest) mission script.
 *
 * Faithful port of the 8 game_Level11_* functions of the level-11 object file. The
 * lifecycle quartet (Initialize/Restart/Finalize/Tick) plus 3 dialogue
 * callbacks (registered via mission_RegisterCondition_40B526 from
 * game_Level11_Initialize_4E2F30) drive the fighter-warning / proton-
 * upgrade dialogue, the per-frame float-reg-7 step-timed escort state
 * machine (squadron check-in, AT-PT arrival, gate-down, Moff Seerdon
 * intro), and the escort-progress music crossfade helper.
 *
 * Original source file: the level-11 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#include "game/game_level11.h"
#include "internal/game_level11_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level11_Initialize_4E2F30(void)
{
    game_Level11_Flag22First_653B00 = 0;
    game_Level11_Flag124First_653B44 = 0;
    game_Level11_FirstGoalDone_653B04 = 0;
    game_Level11_FacilityCamLatch_653B34 = 0;
    game_Level11_ReportInLatch_653B2C = 0;
    game_Level11_ThereTheyAreLatch_653B30 = 0;
    game_Level11_GateDownLatch_653B3C = 0;
    game_Level11_Counter44Latch_653B40 = 0;
    game_Level11_SeerdonIntroLatch_653B38 = 0;
    game_Level11_AtPtNearLatch_653B1C = 0;
    game_Level11_ByteReg0Latch_653B28 = 0;
    game_Level11_ByteReg1Latch_653B0C = 0;
    game_Level11_SpeechBusy_653B18 = 0;
    game_Level11_MusicStartLatch_653B10 = 0;
    game_Level11_EscortMusicRequest_653B20 = 0;
    game_Level11_EscortMusicTarget_653B24 = 3;
    game_Level11_EscortMusicMode_653B08 = 3;
    game_Level11_EscortMusicTimer_653B14 = 0.0f;
    mission_SetClearPrimaryFlagBit_40B3CE(1, 2);
    mission_SetByteRegReturnPrev_40B3A9(0, 0);
    mission_SetByteRegReturnPrev_40B3A9(1, 0);
    mission_SetGameSystemFlag_40B2A3(12, 1);
    mission_SetTieLaserTurnRate_40BB39(7.5f);
    mission_RegisterCondition_40B526(game_Level11_CueFightersA_4E3718, 0x37u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level11_CueWatchFighters_4E373B, 0, 0, 0xBu, 4);
    mission_RegisterCondition_40B526(game_Level11_CueProtonUpgrade_4E375E, 0x5Cu, 1, 0, 0);
    return 0;
}

int __cdecl game_Level11_Restart_4E3067(void)
{
    return 0;
}

int __cdecl game_Level11_Tick_4E306E(float dt)
{
    if (mission_GetCounter_40B390(86) >= 3)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ABORT_MISSION_THE_AT_PTS_HAVE_363, 1.0f);
        return 0;
    }
    if (mission_GetCounter_40B390(87) == 1)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_MISSION_IS_A_93, 1.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_RETURN_TO_BASE_COMMANDER_85, 0.30000001f);
        return 0;
    }
    if (mission_GetGameSystemFlag_40B312(22) == 1 && game_Level11_FirstGoalDone_653B04 == 1 && game_Level11_Flag124First_653B44 == 1)
    {
        mission_SignalMissionComplete_40B4CC();
        mission_QueueEventSong_40BBAA(0);
        game_Level11_EscortMusicRequest_653B20 = 1;
        mission_SetSecondaryFlagBit_40B426(1);
        mission_SetSecondaryFlagBit_40B426(4);
        mission_SetClearPrimaryFlagBit_40B3CE(0, 2);
        mission_SetCutsceneCamera_40B57A(HEAVYLIFTERSHUTTLECAMERA_609598);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_VE_DONE_IT_THE_AT_PTS_HAVE_586, 1.0f);
        return 0;
    }
    if (mission_GetGameSystemFlag_40B312(124) == 1 && game_Level11_FirstGoalDone_653B04 == 1 && game_Level11_Flag22First_653B00 == 1)
    {
        mission_SignalMissionComplete_40B4CC();
        mission_SetClearPrimaryFlagBit_40B3CE(0, 2);
        mission_SetSecondaryFlagBit_40B426(2);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_EXCELLENT_WORK_542, 1.0f);
        return 0;
    }
    if (mission_GetGameSystemFlag_40B312(22) == 1 && !mission_GetGameSystemFlag_40B312(70))
    {
        mission_SetGameSystemFlag_40B2A3(70, 1);
        mission_SetGameSystemFlag_40B2A3(87, 1);
        mission_SetGameSystemFlag_40B2A3(88, 1);
        mission_SetGameSystemFlag_40B2A3(89, 1);
    }
    if (!mission_GetGameSystemFlag_40B312(61))
        mission_SetGameSystemFlag_40B2A3(62, 0);
    if (mission_GetGameSystemFlag_40B312(123) == 1 && !game_Level11_ByteReg0Latch_653B28)
    {
        game_Level11_ByteReg0Latch_653B28 = 1;
        mission_SetByteRegReturnPrev_40B3A9(0, 1u);
    }
    if (mission_GetGameSystemFlag_40B312(125) == 1 && !game_Level11_ByteReg1Latch_653B0C)
    {
        game_Level11_ByteReg1Latch_653B0C = 1;
        mission_SetByteRegReturnPrev_40B3A9(1, 1u);
    }
    /* x87 fcomp + test ah,41h: "<= or unordered" -- a NaN distance passes. */
    if ((!(mission_GetDistanceBoxToPlayer_40B596(AT_PT_01_6095B4) > 16.0f)
         || !(mission_GetDistanceBoxToPlayer_40B596(AT_PT_02_6095C0) > 16.0f)
         || !(mission_GetDistanceBoxToPlayer_40B596(AT_PT_03_6095CC) > 16.0f))
        && !game_Level11_AtPtNearLatch_653B1C)
    {
        game_Level11_AtPtNearLatch_653B1C = 1;
        mission_SetSecondaryFlagBit_40B426(1);
    }
    if (game_Level11_SpeechBusy_653B18 == 1)
        game_Level11_SpeechBusy_653B18 = !(mission_GetFloatReg_40B452(7) >= 12.0f); /* x87: NaN keeps the latch */
    if (game_Level11_SpeechBusy_653B18)
        goto LABEL_56;
    if (mission_GetGameSystemFlag_40B312(22) == 1 && !game_Level11_FirstGoalDone_653B04)
    {
        game_Level11_FirstGoalDone_653B04 = 1;
        game_Level11_Flag22First_653B00 = 1;
        game_Level11_SpeechBusy_653B18 = 1;
        mission_QueueEventSong_40BBAA(0);
        game_Level11_EscortMusicRequest_653B20 = 1;
        mission_SetSecondaryFlagBit_40B426(1);
        mission_SetSecondaryFlagBit_40B426(4);
        mission_SetClearPrimaryFlagBit_40B3CE(0, 2);
        mission_SetCutsceneCamera_40B57A(HEAVYLIFTERSHUTTLECAMERA_6095D8);
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_VE_DONE_IT_THE_AT_PTS_HAVE_586, 1.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_NOW_LET_S_GO_BACK_AND_TAKE_CARE_364, 0.30000001f);
        mission_SetGameSystemFlag_40B2A3(116, 1);
        return 0;
    }
    if (mission_GetGameSystemFlag_40B312(124) == 1 && !game_Level11_FirstGoalDone_653B04)
    {
        game_Level11_FirstGoalDone_653B04 = 1;
        game_Level11_Flag124First_653B44 = 1;
        game_Level11_SpeechBusy_653B18 = 1;
        mission_SetClearPrimaryFlagBit_40B3CE(0, 2);
        mission_SetSecondaryFlagBit_40B426(2);
        mission_SetFloatRegReturnPrev_40B461(7, 9.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_EXCELLENT_WORK_542, 1.0f);
        return 0;
    }
    if (mission_GetGameSystemFlag_40B312(125) == 1 && !game_Level11_FacilityCamLatch_653B34)
    {
        game_Level11_FacilityCamLatch_653B34 = 1;
        game_Level11_SpeechBusy_653B18 = 1;
        mission_QueueEventSong_40BBAA(3u);
        mission_SetFloatRegReturnPrev_40B461(7, 9.0f);
        mission_SetCutsceneCamera_40B57A(FACILITYCAMERA_6095F4);
        mission_FadeOutSpeech_40BB76();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_GOOD_JOB_541, 1.0f);
        return 0;
    }
    if (!game_Level11_ReportInLatch_653B2C)
    {
        game_Level11_ReportInLatch_653B2C = 1;
        game_Level11_SpeechBusy_653B18 = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 6.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_REPORT_IN_264, 0.30000001f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SEVEN_STANDING_BY_66, 0.30000001f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_EIGHT_STANDING_BY_155, 0.30000001f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_NINE_STANDING_BY_605, 0.30000001f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_TEN_STANDING_BY_45, 0.30000001f);
        return 0;
    }
    if (!mission_GetGameSystemFlag_40B312(1) && mission_GetGameSystemFlag_40B312(2) == 1 && !game_Level11_ThereTheyAreLatch_653B30)
    {
        game_Level11_ThereTheyAreLatch_653B30 = 1;
        game_Level11_SpeechBusy_653B18 = 1;
        mission_SetSecondaryFlagBit_40B426(1);
        mission_SetFloatRegReturnPrev_40B461(7, 3.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THERE_THEY_ARE_LOOKS_LIKE_WE_LL_361, 1.0f);
        return 0;
    }
    if (mission_GetGameSystemFlag_40B312(1) == 1 && !game_Level11_GateDownLatch_653B3C)
    {
        game_Level11_GateDownLatch_653B3C = 1;
        game_Level11_SpeechBusy_653B18 = 1;
        mission_SetSecondaryFlagBit_40B426(3);
        mission_SetFloatRegReturnPrev_40B461(7, 8.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THE_GATE_IS_DOWN_REPEAT_THE_GATE_584, 0.5f);
        mission_AddCounter_40B360(44, 2);
        return 0;
    }
    if (mission_GetCounter_40B390(44) == 2 && !game_Level11_Counter44Latch_653B40)
    {
        game_Level11_Counter44Latch_653B40 = 1;
        game_Level11_SpeechBusy_653B18 = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 7.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_LET_S_MAKE_SURE_THEY_GET_TO_THE_362, 0.0f);
        return 0;
    }
    if (game_Level11_ThereTheyAreLatch_653B30 != 1 || game_Level11_SeerdonIntroLatch_653B38)
    {
LABEL_56:
        game_Level11_UpdateEscortMusic_4E3775(dt);
        return 0;
    }
    else
    {
        game_Level11_SeerdonIntroLatch_653B38 = 1;
        game_Level11_SpeechBusy_653B18 = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_REBEL_INTRUDERS_BY_ORDER_OF_MOFF_146, 7.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_MOFF_SEERDON_583, 1.0f);
        return 0;
    }
}

int __cdecl game_Level11_Finalize_4E36E0(void)
{
    int counter86;
    int lostTotal;

    counter86 = mission_GetCounter_40B390(86);
    lostTotal = mission_GetCounter_40B390(88) + counter86;
    mission_SetFriendlySaves_40B4FC(7 - lostTotal);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Dialogue.                                                          */
/* ------------------------------------------------------------------ */

void __cdecl game_Level11_CueFightersA_4E3718(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_FIGHTERS_AT_TWO_SEVEN_173, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_COPY_282, 0.0f);
}

void __cdecl game_Level11_CueWatchFighters_4E373B(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_WATCH_FOR_ENEMY_FIGHTERS_504, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_M_ON_IT_283, 0.0f);
}

void __cdecl game_Level11_CueProtonUpgrade_4E375E(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_SIR_WE_VE_FOUND_SOME_SEEKER_754, 2.0f);
}

/* ------------------------------------------------------------------ */
/*  Escort-music helper.                                               */
/* ------------------------------------------------------------------ */

void __cdecl game_Level11_UpdateEscortMusic_4E3775(float dt)
{
    if (!game_Level11_MusicStartLatch_653B10
        && mission_GetGameSystemFlag_40B312(1) == 1
        && (!mission_GetGameSystemFlag_40B312(100) || mission_GetGameSystemFlag_40B312(125) == 1))
    {
        game_Level11_MusicStartLatch_653B10 = 1;
        game_Level11_EscortMusicTarget_653B24 = 0;
        if (game_Level11_EscortMusicMode_653B08 != 2)
        {
            game_Level11_EscortMusicMode_653B08 = game_Level11_EscortMusicTarget_653B24;
            mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_609604, game_Level11_EscortMusicTarget_653B24);
        }
    }
    if (game_Level11_EscortMusicRequest_653B20 == 1)
    {
        game_Level11_EscortMusicRequest_653B20 = 2;
        game_Level11_EscortMusicTarget_653B24 = 1;
        if (game_Level11_EscortMusicMode_653B08 != 2)
        {
            game_Level11_EscortMusicMode_653B08 = game_Level11_EscortMusicTarget_653B24;
            mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_60961C, game_Level11_EscortMusicTarget_653B24);
        }
    }
    if (mission_GetGameSystemFlag_40B312(124) || mission_GetGameSystemFlag_40B312(125) != 1)
    {
        if (game_Level11_EscortMusicMode_653B08 == 2)
        {
            game_Level11_EscortMusicMode_653B08 = game_Level11_EscortMusicTarget_653B24;
            mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_609664, game_Level11_EscortMusicTarget_653B24);
        }
    }
    else if (mission_GetGameSystemFlag_40B312(111))
    {
        if (game_Level11_EscortMusicMode_653B08 != 2)
        {
            game_Level11_EscortMusicMode_653B08 = 2;
            mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_609634, 2);
        }
        game_Level11_EscortMusicTimer_653B14 = 6.0f;
    }
    else if (game_Level11_EscortMusicMode_653B08 == 2)
    {
        game_Level11_EscortMusicTimer_653B14 -= dt;
        if (!(game_Level11_EscortMusicTimer_653B14 > 0.0f)) /* fires on NaN too (fcomp; test ah,41h at 0x4E38B3) */
        {
            game_Level11_EscortMusicMode_653B08 = game_Level11_EscortMusicTarget_653B24;
            mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_60964C, game_Level11_EscortMusicTarget_653B24);
        }
    }
}
