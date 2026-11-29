/**
 * @file game_level_unused.c
 * @brief Unreferenced level-script hook set (0x4E5C60..0x4E5DDE).
 *
 * Faithful port of the seven functions of a complete level-script object
 * file that sits between level 18 (ends 0x4E5C51, followed by int3 padding)
 * and level 19 (0x4E5DE0): the lifecycle quartet
 * (Initialize/Restart/Finalize/Tick), one condition callback, two timer
 * callbacks and one state global (game_LevelUnused_OutcomeLatch_653BD8).
 *
 * Nothing in the image references the set: no code or data reference to its
 * four hooks exists, and aiSys_LevelFunctions_5E8738 has 20 rows -- row 19
 * points to the empty Level 19 hooks at 0x4E5DE0. The hooks are therefore
 * deliberately NOT entered into the port's level table (aiSys_level.c). The
 * level it scripts is not identified: it plays no speech, sets no camera
 * and names no box.
 *
 * Original source file: an unreferenced level-script object file between
 * level 18 and level 19 (its own translation unit; the source file name is
 * not recorded in the binary).
 */

#include "game/game_level_unused.h"
#include "internal/game_level_unused_internal.h"

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl game_LevelUnused_Initialize_4E5C60(void)
{
    mission_RegisterCondition_40B526(game_LevelUnused_SetFlagRange10To24_4E5C86, 1u, 1, 0, 0);
    game_LevelUnused_OutcomeLatch_653BD8 = 0;
    return 0;
}

void __cdecl game_LevelUnused_SetFlagRange10To24_4E5C86(void)
{
    int flagIdx;

    for (flagIdx = 10; flagIdx < 25; ++flagIdx)
        mission_SetGameSystemFlag_40B2A3(flagIdx, 1);
}

int __cdecl game_LevelUnused_Restart_4E5CB6(void)
{
    return 0;
}

int __cdecl game_LevelUnused_Finalize_4E5CBD(void)
{
    return 0;
}

int __cdecl game_LevelUnused_Tick_4E5CC4(float dt)
{
    int counter3;

    (void)dt;
    if (!game_LevelUnused_OutcomeLatch_653BD8)
    {
        if (mission_GetCounter_40B390(1) == 37 && mission_GetCounter_40B390(2) == 15)
        {
            game_LevelUnused_OutcomeLatch_653BD8 = 1;
            mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_6099E0, 0);
            mission_QueueEventSong_40BBAA(0);
            mission_RegisterTimer_40B557(game_LevelUnused_SignalComplete_4E5DCB, 5.5f);
        }
        else if (mission_GetCounter_40B390(1) == 37 && mission_GetGameSystemFlag_40B312(4) == 1)
        {
            game_LevelUnused_OutcomeLatch_653BD8 = 1;
            mission_TriggerMusicEnter_40BB80(MUSICRNG_LEVELSETTINGS_6099F8, 0);
            mission_QueueEventSong_40BBAA(1u);
            mission_RegisterTimer_40B557(game_LevelUnused_SignalFailed_4E5DD5, 4.5f);
        }
        if (!mission_GetGameSystemFlag_40B312(3) && mission_GetCounter_40B390(3) > 0)
        {
            counter3 = mission_GetCounter_40B390(3);
            if (counter3 == 15 - mission_GetCounter_40B390(2))
                mission_SetGameSystemFlag_40B2A3(3, 1);
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Timer callbacks.                                                    */
/* ------------------------------------------------------------------ */

void __cdecl game_LevelUnused_SignalComplete_4E5DCB(void)
{
    mission_SignalMissionComplete_40B4CC();
}

void __cdecl game_LevelUnused_SignalFailed_4E5DD5(void)
{
    mission_SignalMissionFailed_40B4AD();
}
