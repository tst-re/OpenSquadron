/**
 * @file game_level17.c
 * @brief Level 17 (Death Star) mission script.
 *
 * Faithful port of the 12 game_Level17_* functions of the level-17 object file. The
 * lifecycle quartet (Initialize/Restart/Finalize/Tick) plus 8
 * mission-event callbacks (registered via mission_RegisterCondition_40B526
 * from game_Level17_Initialize_4E5570) drive the Han/Chewie Millennium
 * Falcon assist cutscene, the altitude failure check of the Tick, and the
 * "big thing" / wingman-hit / more-fighters / incoming-TIEs
 * / lost-Rogue-Nine / Wedge-hit / fire-torpedoes dialogue cues.
 *
 * Original source file: the level-17 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#include "game/game_level17.h"
#include "internal/game_level17_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level17_Initialize_4E5570(void)
{
    mission_SetTieLaserTurnRate_40BB39(7.5f);
    mission_RegisterCondition_40B526(game_Level17_HanChewieCutscene_4E56E8, 7u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level17_CueBigThing_4E575D, 0xFu, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level17_CueWingmanHit_4E57A1, 0x10u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level17_CueMoreFighters_4E57C7, 0x11u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level17_CueLostRogueNine_4E5813, 0x15u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level17_CueWedgeHit_4E582A, 0x16u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level17_CueIncomingTies_4E57ED, 0x17u, 1, 0, 0);
    mission_RegisterCondition_40B526(game_Level17_CueFireTorpedoes_4E584D, 0x18u, 1, 0, 0);
    return 0;
}

int __cdecl game_Level17_Restart_4E562C(void)
{
    return 0;
}

int __cdecl game_Level17_Finalize_4E5633(void)
{
    int counter128;
    int counter128Twice;

    counter128 = mission_GetCounter_40B390(128);
    counter128Twice = mission_GetCounter_40B390(128) + counter128;
    mission_SetFriendlySaves_40B4FC(-counter128Twice);
    return 0;
}

int __cdecl game_Level17_Tick_4E566E(float dt)
{
    (void)dt;
    /* double compare (fcomp qword -0.3); a NaN altitude takes the failure branch */
    if (mission_GetActiveCraftAltitude_40B64D() >= -0.3 || mission_GetGameSystemFlag_40B312(100))
    {
        if (mission_GetGameSystemFlag_40B312(10) == 1)
        {
            mission_SignalMissionComplete_40B4CC();
        }
        return 0;
    }
    else
    {
        mission_SetGameSystemFlag_40B2A3(100, 1);
        mission_AddCounter_40B360(101, 1);
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCueDelayed_40BB5D(CUE_LUKE_YOU_VE_SWITCHED_OFF_YOUR_696, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_SKYWALKER_WHAT_ARE_YOU_DOING_496, 0.0f);
        return 0;
    }
}

/* ------------------------------------------------------------------ */
/*  Han/Chewie assist cutscene.                                        */
/* ------------------------------------------------------------------ */

void __cdecl game_Level17_HanChewieCutscene_4E56E8(void)
{
    mission_SetCutsceneCamera_40B57A(CAM_01_6098BC);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_YEE_HA_141, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_HAN_CHEWIE_WHA_WHAT_ARE_YOU_DOING_317, 0.5f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_RAOWR_1, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ROMF_2, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_ROMF_3, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_THANKS_HAN_AND_GOOD_LUCK_319, 0.0f);
    mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_6098C4, 1);
}

/* ------------------------------------------------------------------ */
/*  Dialogue cues.                                                      */
/* ------------------------------------------------------------------ */

void __cdecl game_Level17_CueBigThing_4E575D(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_LOOK_AT_THE_SIZE_OF_THAT_THING_692, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_CUT_THE_CHATTER_WEDGE_HOLD_EM_OFF_322, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_INBOUND_FIGHTERS_AT_TEN_THIRTEEN_486, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_COPY_282, 0.5f);
}

void __cdecl game_Level17_CueWingmanHit_4E57A1(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_HELP_ME_OUT_HERE_147, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_M_HIT_150, 3.5f);
}

void __cdecl game_Level17_CueMoreFighters_4E57C7(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_MORE_FIGHTERS_INBOUND_ON_ONE_491, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_HELP_ME_OUT_HERE_428, 2.5f);
}

void __cdecl game_Level17_CueIncomingTies_4E57ED(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_INCOMING_TIES_582, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_I_COPY_282, 0.5f);
}

void __cdecl game_Level17_CueLostRogueNine_4E5813(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_WE_JUST_LOST_ROGUE_NINE_558, 8.0f);
}

void __cdecl game_Level17_CueWedgeHit_4E582A(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_AH_THEY_GOT_MY_STABILIZER_503, 0.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_SORRY_I_M_OUT_499, 0.0f);
}

void __cdecl game_Level17_CueFireTorpedoes_4E584D(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_FIRE_PROTON_TORPEDOES_537, 8.0f);
}
