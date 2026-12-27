#pragma once

/**
 * @file stdio.h
 * @brief INSANE Stdio module -- bottom of the layered File I/O stack.
 *
 * Raw C-stdio wrapper (@c fopen / @c fread / @c fwrite / @c fclose /
 * @c ftell / @c fseek / @c fflush). No dependencies on other FILIO
 * services; talks directly to the OS filesystem.
 *
 * Module registration: on Init the module registers two services --
 * @c LECMODULE=insane_stdio (lifecycle hooks) and @c FILIO=insane_stdio
 * (the table @ref stdio_FilioVtable_634FC8). Startup / Cleanup are no-ops;
 * Shutdown unregisters both services.
 *
 * Module Init sharing: @c stdio_ModuleVtable_634FB8.Init ==
 * @c bundle_ModuleVtable_634840.Init == @c &stdio_InitStdioModule_520A20.
 *
 * Namespace prefix: stdio_ (module functions), insane_ (Init entry)
 * Original source file: STDIO.C (inside the insane library)
 */

#include "lecshare/types.h"
#include "insane/filio.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Module Init -- registers @c LECMODULE=insane_stdio and @c FILIO=insane_stdio service entries.
 * @param share LecShare vtable from @c lec_Initialize_50B720.
 * @param param Opaque module-init argument. Cached in @c stdio_Config_6B90C4 but never read back.
 * @return Always 0.
 * @details Also shared as the @c Init slot of @c bundle_ModuleVtable_634840.
 *
 * Original: STDIO.C
 */
int __cdecl stdio_InitStdioModule_520A20(struct lec_share *share, void *param);

/**
 * @brief Unregister @c FILIO=insane_stdio and @c LECMODULE=insane_stdio services in that order.
 * @return Return code from the final (@c LECMODULE) @c UnregisterService call. The first (@c FILIO)
 *         return value is discarded.
 */
int stdio_Shutdown_520A61(void);

/**
 * @brief No-op.
 * @details Returns 0.
 */
int stdio_Startup_520A87(void);

/**
 * @brief No-op.
 */
void stdio_Cleanup_520A8E(void);

/**
 * @brief Open a file with @c fopen; a mode that starts with 'w' removes the file first.
 * @param path File path.
 * @param mode Mode string of @c fopen, in lower case.
 * @return The @c FILE as handle, or NULL on failure.
 */
void *__cdecl stdio_Open_520A93(const char *path, const char *mode);

/**
 * @brief Close a file with @c fclose.
 * @param handle Handle from @ref stdio_Open_520A93.
 * @return 0 on success.
 */
int __cdecl stdio_Close_520ABF(void *handle);

/**
 * @brief Read bytes with @c fread.
 * @param handle Handle from @ref stdio_Open_520A93.
 * @param buffer Destination of @p size bytes.
 * @param size Number of bytes; a negative number reads nothing.
 * @return Number of bytes read, less than @p size at the end of the file or on an error.
 */
int __cdecl stdio_Read_520AD0(void *handle, void *buffer, int size);

/**
 * @brief Write bytes with @c fwrite.
 * @param handle Handle from @ref stdio_Open_520A93.
 * @param data The bytes to write.
 * @param size Number of bytes; more than @c INT_MAX writes nothing.
 * @return Number of bytes written.
 */
int __cdecl stdio_Write_520AEB(void *handle, void *data, unsigned int size);

/**
 * @brief Position in the file, from @c ftell.
 * @param handle Handle from @ref stdio_Open_520A93.
 * @return Position in bytes, or -1 on an error.
 */
int __cdecl stdio_Tell_520B06(void *handle);

/**
 * @brief Move the position with @c fseek; a position past the end is kept.
 * @param handle Handle from @ref stdio_Open_520A93.
 * @param offset Offset in bytes from @p origin.
 * @param origin @c SEEK_SET (0), @c SEEK_CUR (1) or @c SEEK_END (2).
 * @return 0 on success.
 */
int __cdecl stdio_Seek_520B17(void *handle, int offset, int origin);

/**
 * @brief Write buffered data to the file with @c fflush.
 * @param handle Handle from @ref stdio_Open_520A93.
 * @return 0 on success.
 */
int __cdecl stdio_Flush_520B30(void *handle);

/* ------------------------------------------------------------------ */
/*  Module-level data (declared extern; defined in insane_stdio.c)     */
/* ------------------------------------------------------------------ */

/** Original: stdio_ModuleVtable (STDIO.C @ 0x634FB8). */
extern struct lec_module_vtable stdio_ModuleVtable_634FB8;

/** Original: stdio_FilioVtable (STDIO.C @ 0x634FC8). */
extern struct insane_filio_vtable stdio_FilioVtable_634FC8;

/** Original: stdio_Share (STDIO.C @ 0x6B90C0) -- cached @c lec_share*. */
extern struct lec_share *stdio_Share_6B90C0;

/** Original: stdio_Config (STDIO.C @ 0x6B90C4) -- cached Init @p param. */
extern void *stdio_Config_6B90C4;

#ifdef __cplusplus
}
#endif
