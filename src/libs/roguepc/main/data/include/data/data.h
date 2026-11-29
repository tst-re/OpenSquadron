#pragma once

/**
 * @file data.h
 * @brief Forward-looking home for the binary's @c data_ namespace --
 *        resource-loading frontend over @c gsys_GetResourceLength /
 *        @c gsys_Malloc / @c gsys_LoadResource / @c gsys_GetData /
 *        @c gsys_UnloadResource.
 *
 * Bottom-of-stack peer to @c gsys.lib, with one cross-namespace
 * read on @c game.lib for the active thread + resource ids.
 *
 * M14.1 seeds the lib with the two resource-loading functions
 * consumed by @c fonts_LoadFxMaterials_4339A3 (and indirectly by
 * upcoming M14.2 callers); future @c data_* function bodies will
 * land here as later milestones reach them.
 *
 * Original namespace: data.c (binary).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Load a named resource into a freshly malloc'd buffer.
 * @param resourceName Resource path (forwarded verbatim to gsys).
 * @param allocFlags gsys allocator flag bits. The argument is 16 bits wide: the original loads only the
 *       low word of EDX, the high word is not part of the value (the port zero-extends). Observed
 *       values: 0, 0x20 (sound/samp_SND), 0x100.
 * @return Allocated buffer (caller frees via @c gsys_free_584960).
 * @details Queries the length, allocates (with @p allocFlags), loads the resource, copies the payload and releases
 *          the handle. Reads @c game_DataResourceId_7051F0 and @c game_ThreadIndex_704FF0.
 *
 * Original: data.c
 */
void *__cdecl data_LoadRawData_469060(const char *resourceName,
                                       int16_t     allocFlags);

/**
 * @brief Load a resource with default alloc flags (0).
 * @param resourceName Resource path.
 * @return Allocated buffer.
 * @details One-line wrapper over @c data_LoadRawData_469060 with @c allocFlags = 0.
 */
void *__cdecl data_LoadRawDataDefault_469116(const char *resourceName);

#ifdef __cplusplus
}
#endif
