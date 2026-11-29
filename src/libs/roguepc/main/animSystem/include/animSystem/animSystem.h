#pragma once

/**
 * @file animSystem.h
 * @brief Named-animation handle cache (animSystem_ namespace).
 *
 * A fixed table of 16 slots maps an animation resource name (shorter than
 * 32 characters) to the data handle loaded for it. The first request for a
 * name loads the resource through the data layer and relocates it through
 * the HAL animation-track code; later requests return the cached handle.
 * The walker objects (AT-AT, AT-PT, AT-ST) share their walk / start / stop /
 * die tracks through this cache.
 *
 * Original source file: AnimSystem.c
 * (D:\Scoundrel\Code\RoguePC\src\main\AnimSystem.c).
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Number of slots in the named-animation cache. */
#define ANIMSYSTEM_CACHE_SLOTS 16

/**
 * @brief One slot of the named-animation cache (36 bytes).
 *
 * A slot is free while @c handle is NULL; @c name is only meaningful for an
 * occupied slot.
 */
struct animSystem_anim_cache_entry
{
    void *handle;   /**< +0x00 Loaded animation data, NULL when the slot is free. */
    char  name[32]; /**< +0x04 NUL-terminated resource name of the loaded data. */
};
_Static_assert(sizeof(struct animSystem_anim_cache_entry) == 36,
               "animSystem_anim_cache_entry must be 36 bytes");
_Static_assert(offsetof(struct animSystem_anim_cache_entry, handle) == 0x00,
               "animSystem_anim_cache_entry.handle @ +0x00");
_Static_assert(offsetof(struct animSystem_anim_cache_entry, name) == 0x04,
               "animSystem_anim_cache_entry.name @ +0x04");

/** Named-animation cache (16 slots); the assertion text calls it anim_Handles. Original: animSystem_AnimCache (AnimSystem.c @ 0x64AB18). */
extern struct animSystem_anim_cache_entry animSystem_AnimCache_64AB18[ANIMSYSTEM_CACHE_SLOTS];

/**
 * @brief Initialise the named-animation cache.
 * @return Always 1.
 * @details Resets the HAL animation-track state (hal_ResetAnimTrackPool_583920), then clears the handle
 *          of every slot so the next lookup of any name loads it fresh.
 */
char animSystem_InitAnimCache_45D0F0(void);

/**
 * @brief Release the named-animation cache.
 * @return Always 1.
 * @details Frees the data of every occupied slot (gsys_free_584960), clears every handle, then resets
 *          the HAL animation-track state (hal_ResetAnimTrackPool_583920).
 */
char animSystem_FreeAnimCache_45D129(void);

/**
 * @brief Return the data handle of a named animation, loading it on first use.
 * @param name Animation resource name, NUL-terminated, shorter than 32 chars.
 * @return Data handle of the animation, or NULL when the cache is full.
 * @details A slot whose name matches returns its handle. Otherwise the name is copied into the last
 *          free slot, the resource is loaded with data_LoadRawDataDefault_469116 and relocated with
 *          hal_RelocateAnimData_583B00. With no free slot the call reports the failed invariant and
 *          returns NULL.
 */
void *__cdecl animSystem_FindOrLoadAnim_45D183(const char *name);

#ifdef __cplusplus
}
#endif
