/**
 * @file dllmodule.h
 * @brief Optional DLL-plugin loader (dependency injection) for LecShare.
 *
 * A NULL-terminated table of plugin DLLs; each entry names a library plus an
 * optional init export that receives the shared @c lec_Share_632950 registry
 * so the plugin can register its services. The retail PC build ships no such
 * table -- reconstructed for module completeness.
 *
 * Original module: lec (source file name not recorded in the binary).
 */
#pragma once

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

struct lec_share;

/**
 * @brief Plugin table entry (16 bytes).
 *
 * Original type: lec_module_entry.
 */
struct lec_module_entry {
    HMODULE handle;         /**< +0x00 out: LoadLibraryA result (0 = unused/failed) */
    LPCSTR  libFileName;    /**< +0x04 DLL file name; NULL terminates the table */
    LPCSTR  initProcName;   /**< +0x08 optional init export (NULL -> load only) */
    int     initArg;        /**< +0x0C second argument passed to the init export */
};
_Static_assert(sizeof(struct lec_module_entry) == 16, "lec_module_entry must be 16 bytes");

/** Init export contract: gets the shared LecShare registry + the entry's arg. */
typedef void (__cdecl *lec_module_init_t)(struct lec_share *share, int arg);

/**
 * @brief Load a single plugin DLL and invoke its optional init export.
 * @param libFileName DLL file name to load.
 * @param initProcName Optional init export name (NULL to load only).
 * @param initArg Second argument forwarded to the init export.
 * @return The loaded module handle, or NULL on load failure.
 * @details Loads @p libFileName; on success, if @p initProcName is non-NULL, resolves it and calls it
 *          as void(lec_share*, int) with the shared LecShare singleton and @p initArg. The init result
 *          is not used and a missing export is not an error: the DLL stays loaded and its handle is
 *          returned.
 */
HMODULE __cdecl lec_LoadModule_50BA0E(LPCSTR libFileName, LPCSTR initProcName, int initArg);
/**
 * @brief Free a previously loaded plugin DLL (FreeLibrary wrapper).
 * @param hModule Module handle from lec_LoadModule_50BA0E.
 * @return FreeLibrary result. May be an incidental value rather than a source-level return.
 */
BOOL    __cdecl lec_FreeModule_50BA60(HMODULE hModule);
/**
 * @brief Resolve an exported symbol in a loaded plugin DLL.
 * @param hModule Loaded module handle.
 * @param procName Export name.
 * @return The export address, or NULL if not found.
 */
FARPROC __cdecl lec_GetModuleProc_50BA6F(HMODULE hModule, LPCSTR procName);
/**
 * @brief Load every plugin DLL in a NULL-terminated entry table.
 * @param table First entry of the plugin table.
 * @details Walks entries until one with a NULL @c libFileName is reached, loading each via
 *          lec_LoadModule_50BA0E and storing the resulting handle back into entry.handle. The table
 *          pointer itself is advanced (argument slot reused as cursor).
 */
void    __cdecl lec_LoadModuleTable_50BA82(struct lec_module_entry *table);
/**
 * @brief Unload every plugin DLL in a NULL-terminated entry table.
 * @param table First entry of the plugin table.
 * @details Walks entries until one with a NULL @c libFileName is reached, freeing each entry.handle
 *          that is non-NULL via lec_FreeModule_50BA60. The stored handle is not cleared. No return
 *          value (see lec_LoadModuleTable_50BA82).
 */
void    __cdecl lec_FreeModuleTable_50BABD(struct lec_module_entry *table);

#ifdef __cplusplus
}
#endif
