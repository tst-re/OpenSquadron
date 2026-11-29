/**
 * @file game_level19.c
 * @brief Level 19 (LucasArts logo) mission script.
 *
 * Faithful port of the 4 game_Level19_* functions of the level-19 object file. The
 * LucasArts logo "level" is a non-interactive splash -- every lifecycle
 * hook has an empty body (returns 0) with no mission.lib dependencies.
 *
 * Original source file: the level-19 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#include "game/game_level19.h"

int __cdecl game_Level19_Initialize_4E5DE0(void)
{
    return 0;
}

int __cdecl game_Level19_Restart_4E5DE7(void)
{
    return 0;
}

int __cdecl game_Level19_Finalize_4E5DEE(void)
{
    return 0;
}

int __cdecl game_Level19_Tick_4E5DF5(float dt)
{
    (void)dt;
    return 0;
}
