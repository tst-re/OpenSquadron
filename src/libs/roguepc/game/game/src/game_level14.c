/**
 * @file game_level14.c
 * @brief Level 14 (Seerdon's Revenge) mission script.
 *
 * Faithful port of the 4 game_Level14_* functions of the level-14 object file. Unlike the
 * neighbouring levels this one registers NO conditions and NO timers -- there
 * is not one call to mission_RegisterCondition_40B526 or
 * mission_RegisterTimer_40B557 anywhere in 0x4E3EE0..0x4E4A2B. Every gate is
 * polled from the Tick instead, so no condition or timer callback ever fires on
 * this level; that is by design, not a stalled mission.
 *
 * Initialize sets 29 game-system flags to 1. The Tick runs three layers:
 * exit gates (civilian losses, bacta losses, flag102 complete), the flag
 * relay chain, and a speech queue interlocked on float register 7 -- a line
 * blocks the queue until that register (a stopwatch, +dt per frame) reaches
 * 6.0, so seeding 4.0 buys a short pause and 0.0 a full one.
 *
 * The five GetBoxLifeCount thresholds (1001/801/601/401/201) are life stages
 * of the MOFF_SEERDON box; bacta losses are counter 30.
 *
 * Original source file: the level-14 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#include "game/game_level14.h"
#include "internal/game_level14_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level14_Initialize_4E3EE0(void)
{
    game_Level14_SpeechBusy_653B6C = 0;
    game_Level14_IntroLatch_653B78 = 0;
    game_Level14_ClusterUpgradeLatch_653B70 = 0;
    game_Level14_BactaLost2Latch_653B74 = 0;
    game_Level14_BactaLost7Latch_653B88 = 0;
    game_Level14_BactaLost10Latch_653B8C = 0;
    game_Level14_CivilianWarnLatch_653B80 = 0;
    game_Level14_SeerdonEntranceLatch_653B84 = 0;
    game_Level14_SeerdonTauntLatch_653B7C = 0;
    game_Level14_SeerdonLife1001Latch_653B68 = 0;
    game_Level14_SeerdonLife801Latch_653B64 = 0;
    game_Level14_SeerdonLife601Latch_653B60 = 0;
    game_Level14_SeerdonLife401Latch_653B5C = 0;
    game_Level14_SeerdonLife201Latch_653B58 = 0;
    game_Level14_Secondary3Latch_653B90 = 0;
    mission_SetGameSystemFlag_40B2A3(21, 1);
    mission_SetGameSystemFlag_40B2A3(22, 1);
    mission_SetGameSystemFlag_40B2A3(23, 1);
    mission_SetGameSystemFlag_40B2A3(24, 1);
    mission_SetGameSystemFlag_40B2A3(28, 1);
    mission_SetGameSystemFlag_40B2A3(29, 1);
    mission_SetGameSystemFlag_40B2A3(32, 1);
    mission_SetGameSystemFlag_40B2A3(33, 1);
    mission_SetGameSystemFlag_40B2A3(35, 1);
    mission_SetGameSystemFlag_40B2A3(36, 1);
    mission_SetGameSystemFlag_40B2A3(37, 1);
    mission_SetGameSystemFlag_40B2A3(40, 1);
    mission_SetGameSystemFlag_40B2A3(41, 1);
    mission_SetGameSystemFlag_40B2A3(42, 1);
    mission_SetGameSystemFlag_40B2A3(44, 1);
    mission_SetGameSystemFlag_40B2A3(45, 1);
    mission_SetGameSystemFlag_40B2A3(46, 1);
    mission_SetGameSystemFlag_40B2A3(47, 1);
    mission_SetGameSystemFlag_40B2A3(48, 1);
    mission_SetGameSystemFlag_40B2A3(49, 1);
    mission_SetGameSystemFlag_40B2A3(50, 1);
    mission_SetGameSystemFlag_40B2A3(86, 1);
    mission_SetGameSystemFlag_40B2A3(87, 1);
    mission_SetGameSystemFlag_40B2A3(88, 1);
    mission_SetGameSystemFlag_40B2A3(89, 1);
    mission_SetGameSystemFlag_40B2A3(90, 1);
    mission_SetGameSystemFlag_40B2A3(91, 1);
    mission_SetGameSystemFlag_40B2A3(92, 1);
    mission_SetGameSystemFlag_40B2A3(93, 1);
    mission_SetFloatRegReturnPrev_40B461(7, 4.0f);
    mission_SetTieLaserTurnRate_40BB39(7.5f);
    return 0;
}

int __cdecl game_Level14_Restart_4E40F7(void)
{
    return 0;
}

int __cdecl game_Level14_Tick_4E40FE(float dt)
{
    (void)dt;
    if (mission_GetCounter_40B390(31) >= 5)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_VE_LOST_TOO_MANY_INNOCENT_380, 0.3f);
        return 0;
    }
    if (mission_GetCounter_40B390(30) >= 13)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THE_BACTA_S_ALMOST_GONE_THERE_S_381, 0.3f);
        return 0;
    }
    if (mission_GetGameSystemFlag_40B312(102) == 1)
    {
        mission_SetSecondaryFlagBit_40B426(4);
        mission_SignalMissionComplete_40B4CC();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_AAAAHHH_481, 0.3f);
        return 0;
    }
    if (mission_GetCounter_40B390(10) >= 26 && mission_GetCounter_40B390(29) >= 14 && !game_Level14_Secondary3Latch_653B90)
    {
        game_Level14_Secondary3Latch_653B90 = 1;
        mission_SetSecondaryFlagBit_40B426(3);
    }
    if (mission_GetCounter_40B390(10) >= 26 && !mission_GetGameSystemFlag_40B312(26))
        mission_SetGameSystemFlag_40B2A3(26, 1);
    if (mission_GetGameSystemFlag_40B312(26) == 1)
    {
        if (mission_GetGameSystemFlag_40B312(108) == 1 && !mission_GetGameSystemFlag_40B312(51))
            mission_SetGameSystemFlag_40B2A3(51, 1);
        if (mission_GetGameSystemFlag_40B312(13) == 1 && !mission_GetGameSystemFlag_40B312(52))
            mission_SetGameSystemFlag_40B2A3(52, 1);
        if (mission_GetGameSystemFlag_40B312(16) == 1 && !mission_GetGameSystemFlag_40B312(53))
            mission_SetGameSystemFlag_40B2A3(53, 1);
        if (mission_GetGameSystemFlag_40B312(19) == 1 && !mission_GetGameSystemFlag_40B312(54))
            mission_SetGameSystemFlag_40B2A3(54, 1);
    }
    if (mission_GetGameSystemFlag_40B312(1) == 1
        && mission_GetGameSystemFlag_40B312(2) == 1
        && !mission_GetGameSystemFlag_40B312(67))
    {
        mission_SetGameSystemFlag_40B2A3(67, 1);
    }
    if (mission_GetGameSystemFlag_40B312(3) == 1
        && mission_GetGameSystemFlag_40B312(85) == 1
        && !mission_GetGameSystemFlag_40B312(68))
    {
        mission_SetGameSystemFlag_40B2A3(68, 1);
    }
    if (mission_GetGameSystemFlag_40B312(4) == 1 && !mission_GetGameSystemFlag_40B312(69))
        mission_SetGameSystemFlag_40B2A3(69, 1);
    if (mission_GetCounter_40B390(4) == 2 && !mission_GetGameSystemFlag_40B312(70))
        mission_SetGameSystemFlag_40B2A3(70, 1);
    if (mission_GetCounter_40B390(5) == 2 && !mission_GetGameSystemFlag_40B312(71))
        mission_SetGameSystemFlag_40B2A3(71, 1);
    if (mission_GetCounter_40B390(6) == 1 && !mission_GetGameSystemFlag_40B312(72))
        mission_SetGameSystemFlag_40B2A3(72, 1);
    if (mission_GetCounter_40B390(7) == 5 && !mission_GetGameSystemFlag_40B312(73))
        mission_SetGameSystemFlag_40B2A3(73, 1);
    if (mission_GetCounter_40B390(8) == 1 && !mission_GetGameSystemFlag_40B312(74))
        mission_SetGameSystemFlag_40B2A3(74, 1);
    if (mission_GetCounter_40B390(9) == 1 && !mission_GetGameSystemFlag_40B312(75))
        mission_SetGameSystemFlag_40B2A3(75, 1);
    if (mission_GetCounter_40B390(11) == 6 && !mission_GetGameSystemFlag_40B312(76))
        mission_SetGameSystemFlag_40B2A3(76, 1);
    if (mission_GetCounter_40B390(12) == 2 && !mission_GetGameSystemFlag_40B312(77))
        mission_SetGameSystemFlag_40B2A3(77, 1);
    if (mission_GetCounter_40B390(13) == 1 && !mission_GetGameSystemFlag_40B312(78))
        mission_SetGameSystemFlag_40B2A3(78, 1);
    if (mission_GetCounter_40B390(14) == 3 && !mission_GetGameSystemFlag_40B312(79))
        mission_SetGameSystemFlag_40B2A3(79, 1);
    if (game_Level14_SpeechBusy_653B6C == 1)
        game_Level14_SpeechBusy_653B6C = !(mission_GetFloatReg_40B452(7) >= 6.0f); /* x87: NaN keeps the latch */
    if (game_Level14_SpeechBusy_653B6C)
        return 0;
    if (!game_Level14_IntroLatch_653B78)
    {
        game_Level14_IntroLatch_653B78 = 1;
        game_Level14_SpeechBusy_653B6C = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 4.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_PICK_YOUR_TARGETS_AND_GO_256, 0.3f);
        return 0;
    }
    if (mission_GetGameSystemFlag_40B312(15) == 1 && !game_Level14_ClusterUpgradeLatch_653B70)
    {
        game_Level14_ClusterUpgradeLatch_653B70 = 1;
        game_Level14_SpeechBusy_653B6C = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 3.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_SIR_WE_VE_FOUND_SOME_CLUSTER_667, 0.3f);
        return 0;
    }
    if (mission_GetCounter_40B390(30) == 2 && !game_Level14_BactaLost2Latch_653B74)
    {
        game_Level14_BactaLost2Latch_653B74 = 1;
        game_Level14_SpeechBusy_653B6C = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WATCH_OUT_FOR_THOSE_BACTA_682, 0.3f);
        return 0;
    }
    if (mission_GetCounter_40B390(30) == 7 && !game_Level14_BactaLost7Latch_653B88)
    {
        game_Level14_BactaLost7Latch_653B88 = 1;
        game_Level14_SpeechBusy_653B6C = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_VE_LOST_A_BACTA_CONTAINER_WE_681, 0.3f);
        return 0;
    }
    if (mission_GetCounter_40B390(30) == 10 && !game_Level14_BactaLost10Latch_653B8C)
    {
        game_Level14_BactaLost10Latch_653B8C = 1;
        game_Level14_SpeechBusy_653B6C = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_RE_LOSING_A_LOT_OF_BACTA_680, 0.3f);
        return 0;
    }
    if (mission_GetCounter_40B390(31) >= 2 && !game_Level14_CivilianWarnLatch_653B80)
    {
        game_Level14_CivilianWarnLatch_653B80 = 1;
        game_Level14_SpeechBusy_653B6C = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_VE_GOT_TO_PROTECT_THOSE_377, 0.3f);
        return 0;
    }
    if (mission_GetCounter_40B390(10) >= 26
        && mission_GetCounter_40B390(29) >= 14
        && mission_GetCounter_40B390(20) >= 4
        && !mission_GetGameSystemFlag_40B312(101)
        && !game_Level14_SeerdonEntranceLatch_653B84)
    {
        game_Level14_SeerdonEntranceLatch_653B84 = 1;
        game_Level14_SpeechBusy_653B6C = 1;
        mission_SetSecondaryFlagBit_40B426(1);
        mission_SetSecondaryFlagBit_40B426(2);
        mission_SetGameSystemFlag_40B2A3(101, 1);
        mission_SetCutsceneCamera_40B57A(MOFF_SEERDON_CAMERA_609750);
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_GREETINGS_COMMANDER_SKYWALKER_SO_471, 0.3f);
        mission_QueueEventSong_40BBAA(4u);
        mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_609764, 1);
        return 0;
    }
    if (mission_GetGameSystemFlag_40B312(101) == 1 && !game_Level14_SeerdonTauntLatch_653B7C)
    {
        game_Level14_SeerdonTauntLatch_653B7C = 1;
        game_Level14_SpeechBusy_653B6C = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_MOFF_SEERDON_378, 0.3f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_DO_YOU_WISH_TO_SURRENDER_NOW_OR_472, 0.3f);
        return 0;
    }
    if (mission_GetBoxLifeCount_40B838(MOFF_SEERDON_60977C) <= 1001 && !game_Level14_SeerdonLife1001Latch_653B68)
    {
        game_Level14_SeerdonLife1001Latch_653B68 = 1;
        game_Level14_SpeechBusy_653B6C = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_AH_YOU_RE_A_VERY_TALENTED_PILOT_473, 0.3f);
        return 0;
    }
    if (mission_GetBoxLifeCount_40B838(MOFF_SEERDON_60978C) <= 801 && !game_Level14_SeerdonLife801Latch_653B64)
    {
        game_Level14_SeerdonLife801Latch_653B64 = 1;
        game_Level14_SpeechBusy_653B6C = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_TOO_BAD_YOU_DIDN_T_JOIN_THE_474, 0.3f);
        return 0;
    }
    if (mission_GetBoxLifeCount_40B838(MOFF_SEERDON_60979C) <= 601 && !game_Level14_SeerdonLife601Latch_653B60)
    {
        game_Level14_SeerdonLife601Latch_653B60 = 1;
        game_Level14_SpeechBusy_653B6C = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_IMPOSSIBLE_476, 0.3f);
        return 0;
    }
    if (mission_GetBoxLifeCount_40B838(MOFF_SEERDON_6097AC) <= 401 && !game_Level14_SeerdonLife401Latch_653B5C)
    {
        game_Level14_SeerdonLife401Latch_653B5C = 1;
        game_Level14_SpeechBusy_653B6C = 1;
        mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_EVEN_IF_YOU_WIN_TODAY_THE_EMPIRE_478, 0.3f);
        return 0;
    }
    if (mission_GetBoxLifeCount_40B838(MOFF_SEERDON_6097BC) > 201 || game_Level14_SeerdonLife201Latch_653B58)
        return 0;
    game_Level14_SeerdonLife201Latch_653B58 = 1;
    game_Level14_SpeechBusy_653B6C = 1;
    mission_SetFloatRegReturnPrev_40B461(7, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_YOU_AND_ROGUE_SQUADRON_WILL_ALL_477, 0.3f);
    return 0;
}

int __cdecl game_Level14_Finalize_4E49F4(void)
{
    int counter30;
    int lostTotal;

    counter30 = mission_GetCounter_40B390(30);
    lostTotal = mission_GetCounter_40B390(31) + counter30;
    mission_SetFriendlySaves_40B4FC(59 - lostTotal);
    return 0;
}
