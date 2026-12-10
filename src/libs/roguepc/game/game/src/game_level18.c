/**
 * @file game_level18.c
 * @brief Level 18 (Hoth) mission script.
 *
 * Faithful port of the thirteen functions of level 18, 0x4E5870..0x4E5C51.
 * The lifecycle quartet plus nine callbacks drive the two reb_generator
 * fail paths, the AT-AT tow-cable cutscene (which also switches both
 * wingmen onto the wingman_to_big_battle spline) and the Rogue-Ten-down
 * cutscene.
 *
 * Initialize registers five conditions and no timers. All four timers are
 * armed later, from the Tick and from the two Arm* callbacks. All
 * references to level 18's four state globals (0x653BC8..0x653BD4) stay
 * inside this file.
 *
 * The unreferenced level-script set that follows this object file in the
 * image (0x4E5C60..0x4E5DDE) is implemented separately in game_level_unused.c.
 *
 * Original source file: the level-18 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#include "game/game_level18.h"
#include "internal/game_level18_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level18_Initialize_4E5870(void)
{
    game_Level18_State0_653BC8 = 0;
    game_Level18_State1_653BCC = 0;
    game_Level18_State3_653BD4 = 0;
    game_Level18_State2_653BD0 = 0;
    mission_RegisterCondition_40B526(game_Level18_ArmAtatCutscene_4E5A54, 0, 0, 2u, 3);
    mission_RegisterCondition_40B526(game_Level18_CueGoodShooting_4E5BA5, 0, 0, 3u, 4);
    mission_RegisterCondition_40B526(game_Level18_ArmRogueCutscene_4E5B1B, 0, 0, 3u, 6);
    mission_RegisterCondition_40B526(game_Level18_CueRogueTenHelp_4E5BF1, 6u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level18_CueDontGetCocky_4E5BCB, 0, 0, 4u, 4);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THE_TRANSPORTS_CAN_T_ESCAPE_700, 0.0f);
    return 0;
}

int __cdecl game_Level18_Restart_4E5917(void)
{
    return 0;
}

int __cdecl game_Level18_Finalize_4E591E(void)
{
    return 0;
}

int __cdecl game_Level18_Tick_4E5925(float dt)
{
    (void)dt;
    if (mission_GetBoxLifeCount_40B838(REB_GENERATOR_6098DC) < 65 && !game_Level18_State0_653BC8)
    {
        mission_SignalMissionFailed_40B4AD();
        game_Level18_State0_653BC8 = 1;
        mission_SetCutsceneCamera_40B57A(CAMERA_FAIL_6098EC);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_WE_NEED_AIR_COVER_17, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_CM14I25_6, 0.0f);
        mission_RegisterTimer_40B557(game_Level18_DamageGeneratorA_4E5C27, 5.0f);
    }
    if (mission_GetGameSystemFlag_40B312(7) == 1 && !game_Level18_State0_653BC8)
    {
        mission_SignalMissionFailed_40B4AD();
        game_Level18_State0_653BC8 = 1;
        mission_SetCutsceneCamera_40B57A(CAMERA_FAIL_6098F8);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_SQUADRON_WE_NEED_AIR_COVER_17, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_CM14I25_6, 0.0f);
        mission_RegisterTimer_40B557(game_Level18_DamageGeneratorB_4E5C3B, 5.0f);
    }
    if (mission_GetCounter_40B390(4) == 8 && !game_Level18_State3_653BD4)
    {
        mission_SignalMissionComplete_40B4CC();
        mission_SetCutsceneCamera_40B57A(CAMERA_WIN_CUT_1_609904);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_GOOD_WORK_ROGUE_SQUADRON_THE_BASE_702, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_DON_T_DO_ANYTHING_FOOLISH_LIKE_703, 1.0f);
        mission_SetSecondaryFlagBit_40B426(3);
        mission_QueueEventSong_40BBAA(7u);
        game_Level18_State3_653BD4 = 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  AT-AT tow-cable cutscene.                                          */
/* ------------------------------------------------------------------ */

void __cdecl game_Level18_ArmAtatCutscene_4E5A54(void)
{
    mission_RegisterTimer_40B557(game_Level18_OnAtatCutscene_4E5A6B, 3.0f);
}

void __cdecl game_Level18_OnAtatCutscene_4E5A6B(void)
{
    mission_SetCutsceneCamera_40B57A(CAMERA_ON_ATAT_609918);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_USE_YOUR_HARPOONS_AND_TOW_CABLES_294, 1.5f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_GO_FOR_THE_LEGS_295, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_HERE_WE_GO_DACK_311, 2.0f);
    mission_SetSecondaryFlagBit_40B426(2);
    mission_SwitchBoxSplinePath_40B78A(WINGMAN_SPEEDER1_609940, WINGMAN_TO_BIG_BATTLE_609928);
    mission_SwitchBoxSplinePath_40B78A(WINGMAN_SPEEDER2_60996C, WINGMAN_TO_BIG_BATTLE_609954);
    game_Level18_State1_653BCC = 1;
    mission_SetGameSystemFlag_40B2A3(120, 1);
    game_Level18_State2_653BD0 = 2;
    mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_609980, 2);
    mission_QueueEventSong_40BBAA(4u);
}

/* ------------------------------------------------------------------ */
/*  Rogue-Ten-down cutscene.                                           */
/* ------------------------------------------------------------------ */

void __cdecl game_Level18_ArmRogueCutscene_4E5B1B(void)
{
    mission_RegisterTimer_40B557(game_Level18_OnRogueCutscene_4E5B4F, 5.0f);
    game_Level18_State2_653BD0 = 1;
    mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_609998, 1);
}

void __cdecl game_Level18_OnRogueCutscene_4E5B4F(void)
{
    mission_SetCutsceneCamera_40B57A(CAMERA_ON_ROGUE_6099B0);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_TEN_IS_DOWN_IN_SECTOR_701, 1.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_COPY_282, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_M_ON_IT_283, 0.0f);
    mission_SetSecondaryFlagBit_40B426(1);
    mission_QueueEventSong_40BBAA(3u);
}

/* ------------------------------------------------------------------ */
/*  Dialogue cues.                                                      */
/* ------------------------------------------------------------------ */

void __cdecl game_Level18_CueGoodShooting_4E5BA5(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_GOOD_SHOOTING_540, 0.5f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THANKS_318, 0.0f);
}

void __cdecl game_Level18_CueDontGetCocky_4E5BCB(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ANOTHER_VICTORY_FOR_ROGUE_560, 0.5f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_DON_T_GET_COCKY_314, 0.0f);
}

void __cdecl game_Level18_CueRogueTenHelp_4E5BF1(void)
{
    if (!game_Level18_State1_653BCC && mission_GetCounter_40B390(3) == 6)
    {
        game_Level18_State1_653BCC = 1;
        mission_PlaySpeechCueDelayed_40BB5D(CUE_ROGUE_TEN_NEEDS_OUR_HELP_550, 0.0f);
    }
}

/* ------------------------------------------------------------------ */
/*  Generator-defence fail paths.                                      */
/* ------------------------------------------------------------------ */

void __cdecl game_Level18_DamageGeneratorA_4E5C27(void)
{
    mission_DamageBox_40B94E(REB_GENERATOR_6099C0, 66);
}

void __cdecl game_Level18_DamageGeneratorB_4E5C3B(void)
{
    mission_DamageBox_40B94E(REB_GENERATOR_6099D0, 801);
}
