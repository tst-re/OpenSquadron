/**
 * @file sfx.c
 * @brief SFX subsystem bootstrap (sfxHolger + sfxJens).
 *
 * Faithful port of sfx_InitAll_4876F2.
 * The function sits between sfxObj_SpawnDetachedPart_4876B9 and
 * shadows_EnsureMaterialLoaded_487710 and has no source-file assertion string.
 */

#include "internal/soundBoxes_internal.h"

void __cdecl sfx_InitAll_4876F2(void)
{
    sfxHolger_Init_482082();
    sfxJens_Init_482450();
}
