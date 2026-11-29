/**
 * @file game_level16.c
 * @brief Level 16 (Beggar's Canyon) mission script.
 *
 * Faithful port of the 6 game_Level16_* functions of the level-16 object file. The
 * lifecycle quartet (Initialize/Restart/Finalize/Tick) plus 2 helpers
 * (a mission_RegisterTimer_40B557 callback and a per-frame music-selection
 * helper called directly from Tick) drive the 1-on-1 race result
 * dispatch, an anti-cheat out-of-bounds latch, and the per-route race
 * music crossfade.
 *
 * Original source file: the level-16 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#include "game/game_level16.h"
#include "internal/game_level16_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level16_Initialize_4E4F40(void)
{
    game_Level16_State1_653BAC = 0;
    game_Level16_State4_653BB8 = 0;
    game_Level16_OutOfBoundsLatch_653BC0 = 0;
    game_Level16_State2_653BB0 = 0;
    game_Level16_State7_653BC4 = 0;
    game_Level16_State3_653BB4 = 0;
    game_Level16_State5_653BBC = 0;
    game_Level16_State0_653BA8 = 0;
    return 0;
}

int __cdecl game_Level16_Restart_4E4F97(void)
{
    return 0;
}

int __cdecl game_Level16_Finalize_4E4F9E(void)
{
    return 0;
}

int __cdecl game_Level16_Tick_4E4FA5(float dt)
{
    if (!mission_IsRetryAttempt_40B4EB() && !game_Level16_State1_653BAC)
    {
        game_Level16_State1_653BAC = 1;
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THIS_IS_IT_BEGGAR_S_CANYON_IT_S_382, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_BIGGS_AND_I_USED_TO_SHOOT_THROUGH_383, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WELL_I_M_AN_OLD_BANTHA_SO_I_D_618, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_I_I_LL_TAKE_THE_LEFT_BRANCH_IF_57, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_I_GUESS_YOU_RE_ON_THE_RIGHT_384, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_YOU_GOT_IT_594, 0.0f);
    }
    if (mission_GetGameSystemFlag_40B312(3) == 1
        && mission_GetGameSystemFlag_40B312(7) == 1
        && !game_Level16_State4_653BB8)
    {
        mission_SignalMissionComplete_40B4CC();
        mission_SetCutsceneCamera_40B57A(CAMERA_WIN_609844);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_AH_WEDGE_STILL_SO_MUCH_TO_LEARN_386, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_RACE_YOU_BACK_595, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_LU21I16_328, 0.0f);
        mission_SetGameSystemFlag_40B2A3(11, 1);
        mission_SetFriendlySaves_40B4FC(3);
        game_Level16_State4_653BB8 = 1;
    }
    if (mission_GetGameSystemFlag_40B312(3) == 1
        && mission_GetGameSystemFlag_40B312(8) == 1
        && !game_Level16_State4_653BB8)
    {
        mission_SignalMissionComplete_40B4CC();
        mission_SetCutsceneCamera_40B57A(CAMERA_WIN_609850);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_I_FEEL_GUILTY_BEATING_YOU_GUYS_I_385, 0.0f);
        mission_SetGameSystemFlag_40B2A3(11, 1);
        mission_SetFriendlySaves_40B4FC(2);
        game_Level16_State4_653BB8 = 1;
    }
    if (mission_GetGameSystemFlag_40B312(3) == 1
        && mission_GetGameSystemFlag_40B312(9) == 1
        && !game_Level16_State4_653BB8)
    {
        mission_SignalMissionComplete_40B4CC();
        mission_SetCutsceneCamera_40B57A(CAMERA_WIN_60985C);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_I_FEEL_GUILTY_BEATING_YOU_GUYS_I_385, 0.0f);
        mission_SetGameSystemFlag_40B2A3(11, 1);
        mission_SetFriendlySaves_40B4FC(1);
        game_Level16_State4_653BB8 = 1;
    }
    if (mission_GetGameSystemFlag_40B312(5) == 1
        && mission_GetGameSystemFlag_40B312(7) == 1
        && !game_Level16_State4_653BB8)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_SetCutsceneCamera_40B57A(CAMERA_LOSE_609868);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WHOA_YOU_LOST_COMMANDER_YOU_MUST_58, 0.0f);
        mission_SetGameSystemFlag_40B2A3(10, 1);
        mission_SetFriendlySaves_40B4FC(0);
        game_Level16_State4_653BB8 = 1;
    }
    if (mission_GetGameSystemFlag_40B312(4) == 1
        && mission_GetGameSystemFlag_40B312(9) == 1
        && !game_Level16_State4_653BB8)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_SetCutsceneCamera_40B57A(CAMERA_LOSE_609874);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WHOA_YOU_LOST_COMMANDER_YOU_MUST_58, 0.0f);
        mission_SetGameSystemFlag_40B2A3(10, 1);
        mission_SetFriendlySaves_40B4FC(0);
        game_Level16_State4_653BB8 = 1;
    }
    if (mission_GetGameSystemFlag_40B312(6) == 1
        && mission_GetGameSystemFlag_40B312(8) == 1
        && !game_Level16_State4_653BB8)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_SetCutsceneCamera_40B57A(CAMERA_LOSE_609880);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WHOA_YOU_LOST_COMMANDER_YOU_MUST_58, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THAT_S_ENOUGH_DACK_323, 0.0f);
        mission_SetGameSystemFlag_40B2A3(10, 1);
        mission_SetFriendlySaves_40B4FC(0);
        game_Level16_State4_653BB8 = 1;
    }
    if (mission_GetGameSystemFlag_40B312(3) == 1
        && !mission_GetGameSystemFlag_40B312(8)
        && !mission_GetGameSystemFlag_40B312(9)
        && !mission_GetGameSystemFlag_40B312(7)
        && !game_Level16_State4_653BB8)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_SetCutsceneCamera_40B57A(CAMERA_LOSE_60988C);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_SOMEONE_S_CHEATING_OUT_THERE_WE_619, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WHOA_YOU_LOST_COMMANDER_YOU_MUST_58, 0.0f);
        game_Level16_State4_653BB8 = 1;
        mission_SetGameSystemFlag_40B2A3(10, 1);
        mission_SetFriendlySaves_40B4FC(0);
    }
    /* x87 fcomp + test ah,1: "< or unordered" -- a NaN altitude passes. */
    if (!(mission_GetActiveCraftAltitude_40B64D() >= -24.0f) && !game_Level16_OutOfBoundsLatch_653BC0)
    {
        game_Level16_OutOfBoundsLatch_653BC0 = 1;
        mission_PlaySpeechCue_40BB46(CUE_SOMEONE_S_CHEATING_OUT_THERE_WE_619);
        mission_AddCounter_40B360(2, 1);
        mission_RegisterTimer_40B557(game_Level16_ResetOobLatch_4E54A0, 1.5f);
    }
    if (mission_GetCounter_40B390(2) >= 2)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_SetCutsceneCamera_40B57A(CAMERA_LOSE_609898);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_SOMEONE_S_CHEATING_OUT_THERE_WE_619, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_WHOA_YOU_LOST_COMMANDER_YOU_MUST_58, 0.0f);
        game_Level16_State4_653BB8 = 1;
        mission_SetGameSystemFlag_40B2A3(10, 1);
        mission_SetFriendlySaves_40B4FC(0);
    }
    if (mission_GetGameSystemFlag_40B312(20) == 1 && !game_Level16_State2_653BB0)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_SKYWALKER_WHAT_ARE_YOU_DOING_496, 0.0f);
        game_Level16_State2_653BB0 = 1;
    }
    if (mission_GetGameSystemFlag_40B312(21) == 1 && !game_Level16_State7_653BC4)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_SKYWALKER_WHAT_ARE_YOU_DOING_496, 0.0f);
        game_Level16_State7_653BC4 = 1;
    }
    if (mission_GetGameSystemFlag_40B312(22) == 1 && !game_Level16_State3_653BB4)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_SKYWALKER_WHAT_ARE_YOU_DOING_496, 0.0f);
        game_Level16_State3_653BB4 = 1;
    }
    game_Level16_UpdateRaceMusic_4E54AF(dt);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Anti-cheat timer / race music.                                     */
/* ------------------------------------------------------------------ */

void __cdecl game_Level16_ResetOobLatch_4E54A0(void)
{
    game_Level16_OutOfBoundsLatch_653BC0 = 0;
}

void __cdecl game_Level16_UpdateRaceMusic_4E54AF(float dt)
{
    (void)dt;
    if (game_Level16_State5_653BBC)
    {
        if (!game_Level16_State0_653BA8)
        {
            if (mission_GetGameSystemFlag_40B312(3))
            {
                game_Level16_State0_653BA8 = 1;
                mission_QueueEventSong_40BBAA(0);
            }
            else if (game_Level16_State4_653BB8)
            {
                game_Level16_State0_653BA8 = 1;
                mission_QueueEventSong_40BBAA(1u);
            }
        }
    }
    else
    {
        if (mission_GetGameSystemFlag_40B312(9))
        {
            game_Level16_State5_653BBC = 1;
        }
        else if (mission_GetGameSystemFlag_40B312(8))
        {
            game_Level16_State5_653BBC = 2;
        }
        else if (mission_GetGameSystemFlag_40B312(7))
        {
            game_Level16_State5_653BBC = 3;
        }
        mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_6098A4, game_Level16_State5_653BBC);
    }
}
