#pragma once

/**
 * @file symtable_internal.h
 * @brief Per-startup state owned by the SYMTABLE module.
 *
 * These globals are private to the lib -- public consumers go through
 * the service vtable in @c symtable/service.h.
 *
 * Original source file: SYMBOL.C
 */

#include "lecshare/types.h"
#include "insane/memory.h"
#include "insane/stdfile.h"
#include "insane/services.h"  /* struct virtherc_vtable */

#ifdef __cplusplus
extern "C" {
#endif

/* struct virtherc_vtable (VIRTHERC=debug console) is owned by insane/services.h. */

/**
 * @brief Cached LecShare API pointer. Set by InitClamiSymtableModule.
 *
 * Original: symtable_Share (SYMBOL.C @ 0x6B4940)
 */
extern struct lec_share *symtable_Share_6B4940;

/**
 * @brief Opaque module param (from Init); passed to GetService for
 *        per-module config string.
 *
 * Original: symtable_Config (SYMBOL.C @ 0x6B4948)
 */
extern void *symtable_Config_6B4948;

/**
 * @brief MEMORY=workspace handle acquired in Startup.
 *
 * Original: symtable_MemoryService (SYMBOL.C @ 0x6B4934)
 */
extern struct memory_buffers_vtable *symtable_MemoryService_6B4934;

/**
 * @brief FILE=io handle acquired in Startup (used by Save/Load).
 *
 * Original: symtable_FileService (SYMBOL.C @ 0x6B4938)
 */
extern struct stdfile_file_vtable *symtable_FileService_6B4938;

/**
 * @brief Optional VIRTHERC=debug handle (NULL if module unavailable).
 *
 * Original: symtable_VirthercService (SYMBOL.C @ 0x6B4944)
 */
extern struct virtherc_vtable *symtable_VirthercService_6B4944;

/**
 * @brief Default capacity argument used by Startup -> AllocTable.
 *        Initialised to 256 by InitClamiSymtableModule.
 *
 * Original: symtable_DefaultCapacity (SYMBOL.C @ 0x6B493C)
 */
extern int symtable_DefaultCapacity_6B493C;

/**
 * @brief Live entry count (incremented by AllocEntry, decremented by
 *        FreeEntry).
 *
 * Original: symtable_Count (SYMBOL.C @ 0x6B494C)
 */
extern int symtable_Count_6B494C;

/**
 * @brief Pointer to the entry pool allocated by AllocTable
 *        (24 bytes per entry, capacity slots).
 *
 * Original: symtable_Entries (SYMBOL.C @ 0x6B4950)
 */
extern struct symtable_entry *symtable_Entries_6B4950;

#ifdef __cplusplus
}
#endif
