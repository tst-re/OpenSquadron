#pragma once

/**
 * @file rogueMemory_internal.h
 * @brief Private layout of the Rogue Memory module -- struct-size guards
 *        and module-scope @c extern declarations.
 *
 * @c rogueMemory_vtable is 12 bytes (3 function pointers x 4 bytes on
 * Win32). The @c lec_module_vtable is 16 bytes (4 slots).
 */

#include "rogue/memory.h"

#ifdef __cplusplus
extern "C" {
#endif

/* -- Layout guards ---------------------------------------------------- */

_Static_assert(sizeof(struct rogueMemory_vtable) == 12,
               "rogueMemory_vtable size changed -- binary layout regression.");
_Static_assert(sizeof(struct lec_module_vtable) == 16,
               "lec_module_vtable size changed -- binary layout regression.");

/* -- Cross-TU state --------------------------------------------------- */

/**
 * @brief Cached LecShare API pointer. Set by @c InitMemoryModule.
 *
 * Original: rogueMemory_Share (rogueMemory.c @ 0x65881C)
 */
extern struct lec_share *rogueMemory_Share_65881C;

/**
 * @brief Opaque module param. Set by @c InitMemoryModule.
 *
 * Original: rogueMemory_Config (rogueMemory.c @ 0x658820)
 */
extern void *rogueMemory_Config_658820;

/**
 * @brief Live-byte counter incremented on alloc, decremented on free.
 *
 * Read by @ref rogueMemory_LogMemoryUsage_4EA1E6.
 *
 * Original: rogueMemory_TotalUsage (rogueMemory.c @ 0x658824)
 */
extern int rogueMemory_TotalUsage_658824;

/** Running number printed by rogueMemory_LogMemoryUsage_4EA1E6. */
extern int rogueMemory_LogCounter_658828;

#ifdef __cplusplus
}
#endif
