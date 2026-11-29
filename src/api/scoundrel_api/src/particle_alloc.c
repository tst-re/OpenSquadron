/**
 * @file particle_alloc.c
 * @brief Zero-filling allocator the particle group uses instead of calling gsys_Malloc_5846F0 directly.
 *
 * The particle, message and bridge sources are compiled with gsys_Malloc_5846F0 redefined to scoundrel_particle_MallocZero
 * (see scoundrel_api.vcxproj). The real allocator returns uninitialised memory, like in the game; the old
 * particle_bridge used calloc, and the managed tests rely on a run being reproducible (same seed, same sprites), so the
 * blocks are zeroed here. This file is compiled WITHOUT the redefinition and calls the real gsys allocator.
 *
 * The zero fill is no longer what makes the reported data reproducible: the only reported value that came from
 * unwritten pool memory (the sprite colour of particles without a colour animation) is reported as 0 by
 * scoundrel_particle_GetSprites itself. The zero fill is kept on purpose as a defence: it keeps any other unwritten field of the
 * engine's blocks at 0, as the old calloc-based bridge did, so a field the poison experiment could not reach (it ran
 * 19 presets, 90 frames, one seed) stays deterministic.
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
