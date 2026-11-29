/**
 * @file game_level13.c
 * @brief Level 13 (Sullust) mission script.
 *
 * Faithful port of the 6 game_Level13_* functions of the level-13 object file. The
 * lifecycle quartet (Initialize/Restart/Finalize/Tick) plus 2
 * mission-event callbacks (registered via mission_RegisterCondition_40B526
 * from game_Level13_Initialize_4E3DD0) drive the transmitter/proton-upgrade
 * dialogue and the 12-transmitter capacitor-destruction cutscene.
 *
 * Original source file: the level-13 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#include "game/game_level13.h"
#include "internal/game_level13_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level13_Initialize_4E3DD0(void)
{
    game_Level13_CapacitorCutsceneLatch_653B54 = 0;
    mission_SetTieLaserTurnRate_40BB39(7.5f);
    mission_RegisterCondition_40B526(game_Level13_CueTransmitterDown_4E3EB4, 0, 0, 0x32u, 1);
    mission_RegisterCondition_40B526(game_Level13_CueProtonUpgrade_4E3EC6, 0, 0, 0x64u, 1);
    return 0;
}

int __cdecl game_Level13_Restart_4E3E18(void)
{
    return 0;
}

int __cdecl game_Level13_Finalize_4E3E1F(void)
{
    return 0;
}

int __cdecl game_Level13_Tick_4E3E26(float dt)
{
    (void)dt;
    if (mission_GetCounter_40B390(60) >= 1)
        mission_SignalMissionComplete_40B4CC();
    if (mission_GetCounter_40B390(50) == 12 && !game_Level13_CapacitorCutsceneLatch_653B54)
    {
        game_Level13_CapacitorCutsceneLatch_653B54 = 1;
        mission_SetCutsceneCamera_40B57A(CAMERA_01_60972C);
        mission_SetSecondaryFlagBit_40B426(1);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_THAT_SHOULD_DO_IT_THE_SHIELD_245, 0.0f);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_LET_S_ALL_RENDEZVOUS_BACK_AT_THE_370, 0.5f);
        mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_609738, 0);
        mission_QueueEventSong_40BBAA(3u);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Dialogue.                                                          */
/* ------------------------------------------------------------------ */

void __cdecl game_Level13_CueTransmitterDown_4E3EB4(void)
{
    mission_PlaySpeechCue_40BB46(CUE_OKAY_THAT_S_ONE_YOU_KNOW_WHAT_TO_369);
}

void __cdecl game_Level13_CueProtonUpgrade_4E3EC6(void)
{
    mission_PlaySpeechCue_40BB46(CUE_SIR_WE_VE_FOUND_SOME_SEEKER_754);
}
