#pragma once

/**
 * @file lecshare_registry_internal.h
 * @brief Private @c lec_state_block layout -- the 0x1818-byte region
 *        the original binary @c memset()'s at boot.
 *
 * Layout is binary-faithful (H2 decompiler fix, applied during milestone 3.1
 * recon). Total size @c 0x1818 = 6168 bytes. The block's upper neighbour
 * @c lec_FindCacheIndex_6B4808 sits at offset @c 0x1818 exactly and is
 * NOT part of the memset region -- it is a file-scope global initialised
 * lazily by @ref lec_FindService_50BFB8.
 *
 * Field offsets verified against the original binary:
 *   initDone           @ 0x0000
 *   animConfig         @ 0x0004
 *   moduleListString   @ 0x0008
 *   lastStartedModule  @ 0x000C
 *   serviceCount       @ 0x0010
 *   serviceTable[512]  @ 0x0014 (0x1800 bytes = 512 * 12)
 *   findCache          @ 0x1814
 *   <end>              @ 0x1818
 */

#include <stddef.h>

#include "lecshare/types.h"

/**
 * @brief 0x1818-byte state block. Backs @c lec_StateBlock_6B2FF0.
 *
 * Field names match the decompiler struct installed via H2. Any rename must be
 * applied to the decompiler data first so that the decomp stays in sync.
 */
struct lec_state_block {
    int                       initDone;             /**< +0x0000, 0 until lec_Initialize has run the init table, then 1. */
    char                     *animConfig;            /**< +0x0004, second-chance config string.     */
    char                     *moduleListString;      /**< +0x0008, primary config string.             */
    struct lec_service_entry *lastStartedModule;     /**< +0x000C, last Startup()'d module.          */
    unsigned int              serviceCount;          /**< +0x0010, high-water slot index.            */
    struct lec_service_entry  serviceTable[512];     /**< +0x0014, 0x1800 bytes.                      */
    struct lec_service_entry *findCache;             /**< +0x1814, FindService iterator cache.        */
};

/* -- Sanity checks: guard against struct-layout regressions. -- */

_Static_assert(sizeof(struct lec_service_entry) == 12,
               "lec_service_entry size changed -- binary layout regression.");
_Static_assert(sizeof(struct lec_module_vtable) == 16,
               "lec_module_vtable size changed -- binary layout regression.");
_Static_assert(sizeof(struct lec_module_def) == 8,
               "lec_module_def size changed -- binary layout regression.");
_Static_assert(sizeof(struct lec_interface_entry) == 12,
               "lec_interface_entry size changed -- binary layout regression.");
_Static_assert(sizeof(struct lec_share) == 36,
               "lec_share size changed -- binary layout regression.");
_Static_assert(sizeof(struct lec_state_block) == 0x1818,
               "lec_state_block size must be exactly 0x1818 bytes.");
_Static_assert(offsetof(struct lec_state_block, serviceTable) == 0x0014,
               "lec_state_block.serviceTable must be at +0x0014.");
_Static_assert(offsetof(struct lec_state_block, findCache) == 0x1814,
               "lec_state_block.findCache must be at +0x1814.");

/* ------------------------------------------------------------------ */
/*  Cross-TU state shared inside the lecshare library.                 */
/* ------------------------------------------------------------------ */

/**
 * @brief The singleton state block. Zero-initialised by the BSS.
 *
 * Original: lec_StateBlock (@ 0x6B2FF0).
 */
extern struct lec_state_block lec_StateBlock_6B2FF0;

/**
 * @brief Cached type-name key for @ref lec_FindService_50BFB8.
 *
 * Original: lec_FindCacheName (@ 0x6B0F88).
 */
extern char lec_FindCacheName_6B0F88[100];

/**
 * @brief Index of the cached entry in @c lec_FindCacheName_6B0F88.
 *
 * Sits at @c 0x6B4808 -- immediately past the state block. Not zeroed
 * by @c lec_InitState. Initial value -1 (as in the binary); it is only
 * read while @c findCache is valid, and every FindService call that sets
 * @c findCache assigns it first.
 *
 * Original: lec_FindCacheIndex (@ 0x6B4808).
 */
extern int lec_FindCacheIndex_6B4808;
