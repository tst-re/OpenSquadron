#pragma once

/**
 * @file gsys_resource_internal.h
 * @brief Private Resource Manager layouts -- not part of the public API.
 *
 * The only struct that must stay private is @ref gsys_resource (the package
 * slot). Its 77-byte pack(1) layout is irregular and leaks via pointer
 * arithmetic in the original pseudocode; exposing it publicly would invite
 * callers to poke at it.
 */

#include <stddef.h>
#include <stdint.h>

#include "gsys/resource.h"

/* ------------------------------------------------------------------ */
/*  Package slot.                                                     */
/* ------------------------------------------------------------------ */

#pragma pack(push, 1)

/**
 * @brief One registered package slot.
 *
 * Matches the original binary layout exactly. @c sizeof is 77 bytes
 * (0x4D) under pack(1). The first two 32-byte blocks are string buffers:
 * @c name (only its first byte is written, set to 0 by RegisterResource)
 * and @c path_prefix (read as the prefix of every lookup).
 */
struct gsys_resource {
    char                 name[32];      /**< +0x00 (first byte zeroed by Register).   */
    char                 path_prefix[32];/**< +0x20 NUL-terminated path prefix buffer. */
    struct gsys_resource_entry *directory; /**< +0x40 entry array loaded from .DAT.   */
    int                  base_offset;   /**< +0x44 (== dictionary entry's data_offset). */
    int                  entry_count;   /**< +0x48 (directory_size / sizeof entry).   */
    char                 used;          /**< +0x4C 1 = slot in use.                   */
};

_Static_assert(sizeof(struct gsys_resource) == 0x4D,
               "gsys_resource must remain 77 bytes (pack-1).");
_Static_assert(offsetof(struct gsys_resource, path_prefix) == 0x20 &&
               offsetof(struct gsys_resource, directory) == 0x40 &&
               offsetof(struct gsys_resource, base_offset) == 0x44 &&
               offsetof(struct gsys_resource, entry_count) == 0x48 &&
               offsetof(struct gsys_resource, used) == 0x4C,
               "gsys_resource field offsets changed.");

#pragma pack(pop)
