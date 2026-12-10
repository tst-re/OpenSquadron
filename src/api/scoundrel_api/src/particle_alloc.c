/**
 * @file particle_alloc.c
 * @brief Zero-filling allocator the particle group uses instead of calling gsys_Malloc_5846F0 directly.
 *
 * The particle, message and particle-group sources are compiled with gsys_Malloc_5846F0 redefined to
 * scoundrel_particle_MallocZero (see scoundrel_api.vcxproj). The real allocator returns uninitialised memory, like in the
 * game; a host expects a run to be reproducible (same seed, same sprites), so the blocks are zeroed here. This file is
 * compiled WITHOUT the redefinition and calls the real gsys allocator.
 *
 * The only reported value that comes from unwritten pool memory (the sprite colour of particles without a colour
 * animation) is reported as 0 by scoundrel_particle_GetSprites itself. The zero fill keeps every other unwritten field of
 * the engine's blocks at 0, so the output stays deterministic.
 */

#include <string.h>

#include "gsys/memory.h"

/** @brief gsys_Malloc_5846F0 plus zero fill of the @p size bytes handed out. */
void *__stdcall scoundrel_particle_MallocZero(unsigned int size, int flags)
{
    void *block = gsys_Malloc_5846F0(size, flags);

    if (block != NULL)
        memset(block, 0, size);
    return block;
}
