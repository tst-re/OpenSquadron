/**
 * @file nop.c
 * @brief Two release-build no-op instrumentation hooks.
 *
 * Faithful 1:1 port. Both functions consist of a single @c ret in the shipping
 * binary; their original instrumentation bodies were compiled out for the
 * release build. The call sites are preserved (nop_StubA is pinged once on the
 * controller / cockpit init path; nop_NonArcadeHook is called from ~14 AI /
 * vehicle damage-handler sites), but neither has any observable effect.
 *
 * Original source file: co-located with song_mgr.c (linker adjacency only).
 */

#include "nop/nop.h"

void __cdecl nop_StubA_48AEEA(void)
{
    ;
}

void __cdecl nop_NonArcadeHook_48AEEF(void)
{
    ;
}
