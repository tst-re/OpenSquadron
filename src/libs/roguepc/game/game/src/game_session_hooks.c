/**
 * @file game_session_hooks.c
 * @brief Empty hooks at the start and the end of a frontend or cutscene
 *        session.
 *
 * Original object file at 0x488860 (source file name unknown).
 */

#include "game/frontend.h"
#include "game/game_mission_infra.h"

void __cdecl game_SessionStartHook_488860(int sessionKind)
{
    (void)sessionKind;
}

void __cdecl game_SessionEndHook_48886A(void)
{
    ;
}
