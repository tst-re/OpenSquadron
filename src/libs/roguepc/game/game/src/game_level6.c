/**
 * @file game_level6.c
 * @brief Level 6 (Imperial Construction Yards) mission script.
 *
 * Lifecycle hooks (Initialize/Restart/Finalize/Tick, row 6 of the level
 * table aiSys_LevelFunctions_5E8738) plus four condition callbacks
 * registered by game_Level6_Initialize_4E1530 (scanner / bombs-upgrade
 * cues, MUSICRNG_LevelSettings music enter). The Tick resolves the
 * scanner alert failure, the scanner/factory objectives and completion.
 *
 * Original source: the Level6 object file of the game module (its source file name is not known).
 */

#include "game/game_level6.h"
#include "internal/game_level6_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_Level6_Initialize_4E1530(void)
{
    mission_SetTieLaserTurnRate_40BB39(15.0f);
    mission_RegisterCondition_40B526(game_Level6_CueTakeOutScanners_4E176B, 0, 0, 0x14u, 1);
    mission_RegisterCondition_40B526(game_Level6_CueNearScanners_4E1791, 0, 0, 0x15u, 1);
    mission_RegisterCondition_40B526(game_Level6_CueBombsUpgrade_4E17A3, 0, 0, 0xDu, 1);
    mission_RegisterCondition_40B526(game_Level6_EnterLevelMusic_4E17B5, 0x7Fu, 1, 0, 0);
    return 0;
}

int __cdecl game_Level6_Restart_4E1598(void)
{
    return 0;
}

int __cdecl game_Level6_Finalize_4E159F(void)
{
    return 0;
}

int __cdecl game_Level6_Tick_4E15A6(float dt)
{
    (void)dt;
    if (mission_GetCounter_40B390(34) == 1
        || mission_GetCounter_40B390(35) == 1
        || mission_GetCounter_40B390(36) == 1
        || mission_GetCounter_40B390(37) == 1
        || mission_GetCounter_40B390(38) == 1
        || mission_GetCounter_40B390(39) == 1)
    {
        mission_SignalMissionFailed_40B4AD();
        mission_PlaySpeechCue_40BB46(CUE_THE_BASE_IS_ALERTED_YOUR_SECURITY_101);
        return 0;
    }

    if (mission_GetCounter_40B390(98) == 6 && !mission_GetGameSystemFlag_40B312(98))
    {
        mission_SetGameSystemFlag_40B2A3(98, 1);
        mission_AddCounter_40B360(99, 1);
        mission_PlaySpeechCueDelayed_40BB5D(CUE_GOOD_JOB_ROGUES_THEY_RE_BLIND_NOW_100, 0.0f);
        mission_SetSecondaryFlagBit_40B426(1);
    }
    if (mission_GetCounter_40B390(50) == 4 && !mission_GetGameSystemFlag_40B312(99))
    {
        mission_SetGameSystemFlag_40B2A3(99, 1);
        mission_AddCounter_40B360(99, 1);
    }
    if (mission_GetGameSystemFlag_40B312(40) == 1)
        mission_SetSecondaryFlagBit_40B426(2);
    if (mission_GetGameSystemFlag_40B312(125) == 1)
        mission_SetSecondaryFlagBit_40B426(3);
    if (mission_GetCounter_40B390(99) == 2 && !mission_GetGameSystemFlag_40B312(11))
    {
        mission_SetGameSystemFlag_40B2A3(11, 1);
        mission_SignalMissionComplete_40B4CC();
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Dialogue / music.                                                  */
/* ------------------------------------------------------------------ */

void __cdecl game_Level6_CueTakeOutScanners_4E176B(void)
{
    mission_PlaySpeechCueDelayed_40BB5D(CUE_REMEMBER_TAKE_OUT_THOSE_SCANNERS_99, 1.0f);
    mission_PlaySpeechCueDelayed_40BB5D(CUE_FORM_UP_257, 1.6f);
}

void __cdecl game_Level6_CueNearScanners_4E1791(void)
{
    mission_PlaySpeechCue_40BB46(CUE_WE_RE_GETTING_A_LITTLE_CLOSE_TO_336);
}

void __cdecl game_Level6_CueBombsUpgrade_4E17A3(void)
{
    mission_PlaySpeechCue_40BB46(CUE_SIR_WE_VE_FOUND_SOME_ADVANCED_662);
}

void __cdecl game_Level6_EnterLevelMusic_4E17B5(void)
{
    mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_609448, 0);
}
