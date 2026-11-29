#pragma once

/**
 * @file insane_memory_internal.h
 * @brief Private layout of the INSANE Memory module -- bi-sentinel
 *        tracking-list types + helpers (now public; see
 *        @c list/list.h) plus all file-scope globals touched by
 *        the module.
 *
 * The struct definitions and the three list helpers
 * (@ref list_Init_550A90,
 * @ref list_Insert_550ABD,
 * @ref list_Unlink_550B29) live in the list library (@c list/list.h), which
 * is shared with every module that keeps a list (for example @c symtable,
 * whose @c symtable_entry embeds a @c list_head as @c varList). This file
 * just pulls in the public types and adds the module-private state below.
 */

#include <stddef.h>

#include "list/list.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Cross-TU state.                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Cached LecShare API pointer. Set by InitMemoryModule.
 *
 * Original: memory_Share (insane.c @ 0x6CE658)
 */
extern struct lec_share *memory_Share_6CE658;

/**
 * @brief Configuration pointer. Set by InitMemoryModule, read nowhere.
 *
 * Original: memory_Config (insane.c @ 0x6CE65C)
 */
extern void *memory_Config_6CE65C;

/**
 * @brief Sum of (size + 4) of the live debug blocks. Raised AFTER TrackAlloc,
 *        lowered BEFORE TrackFree; printed in every log line.
 *
 * Original: memory_TotalUsage (insane.c @ 0x6CE660)
 */
extern int memory_TotalUsage_6CE660;

/**
 * @brief High-water mark of @ref memory_TotalUsage_6CE660 as sampled in
 *        TrackAlloc (lags by the allocation being tracked). Never reset.
 *
 * Original: memory_PeakUsage (insane.c @ 0x6CE664)
 */
extern int memory_PeakUsage_6CE664;

/**
 * @brief The tracking list singleton. BSS-zeroed by the OS; primed into
 *        its bi-sentinel state by @c InitMemoryModule.
 *
 * Original: memory_TrackList (insane.c @ 0x6CE648)
 */
extern struct list_head memory_TrackList_6CE648;

/* The bi-sentinel list helpers (InitTrackList / InsertEntry /
 * UnlinkEntry) are declared in @c list/list.h, included above. */

#ifdef __cplusplus
}
#endif
