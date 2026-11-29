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
 * (the @ref stdio_filio_vtable). Startup / Cleanup are no-ops;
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

#include <stdio.h>  /* CRT FILE* */

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Typed 7-slot FILIO vtable emitted at @c stdio_FilioVtable_634FC8.
 *
 * Handle type is @c FILE*. Layout is byte-compatible
 * with the generic @ref insane_filio_vtable (both are 7 x 4-byte
 * function pointers = 28 bytes on Win32); consumer code that holds a
 * service pointer obtained via @c GetService("FILIO=insane_stdio")
 * may reinterpret this vtable as @ref insane_filio_vtable.
 */
struct stdio_filio_vtable {
    FILE  *(__cdecl *Open_520A93) (char *path, char *mode);
    int    (__cdecl *Close_520ABF)(FILE *stream);
    size_t (__cdecl *Read_520AD0) (FILE *stream, void *buffer, size_t size);
    size_t (__cdecl *Write_520AEB)(FILE *stream, void *buffer, size_t size);
    int    (__cdecl *Tell_520B06) (FILE *stream);
    int    (__cdecl *Seek_520B17) (FILE *stream, int offset, int origin);
    int    (__cdecl *Flush_520B30)(FILE *stream);
};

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
 * @brief FILIO vtable slot 0 -- @c fopen wrapper.
 * @param path File path.
 * @param mode Mode string (@c "r", @c "rb", @c "w", @c "wb", ...).
 * @return New @c FILE* handle, or NULL on failure.
 */
FILE *__cdecl stdio_Open_520A93(char *path, char *mode);

/**
 * @brief FILIO vtable slot 1 -- @c fclose wrapper.
 */
int __cdecl stdio_Close_520ABF(FILE *stream);

/**
 * @brief FILIO vtable slot 2 -- @c fread with 1-byte elements.
 * @details Returns the number of bytes read (0..@p size).
 */
size_t __cdecl stdio_Read_520AD0(FILE *stream, void *buffer, size_t size);

/**
 * @brief FILIO vtable slot 3 -- @c fwrite with 1-byte elements.
 * @details Returns the number of bytes written (0..@p size).
 */
size_t __cdecl stdio_Write_520AEB(FILE *stream, void *buffer, size_t size);

/**
 * @brief FILIO vtable slot 4 -- @c ftell wrapper.
 */
int __cdecl stdio_Tell_520B06(FILE *stream);

/**
 * @brief FILIO vtable slot 5 -- @c fseek wrapper.
 * @param origin @c SEEK_SET (0), @c SEEK_CUR (1), or @c SEEK_END (2).
 */
int __cdecl stdio_Seek_520B17(FILE *stream, int offset, int origin);

/**
 * @brief FILIO vtable slot 6 -- @c fflush wrapper.
 */
int __cdecl stdio_Flush_520B30(FILE *stream);

/* ------------------------------------------------------------------ */
/*  Module-level data (declared extern; defined in insane_stdio.c)     */
/* ------------------------------------------------------------------ */

/** Original: stdio_ModuleVtable (STDIO.C @ 0x634FB8). */
extern struct lec_module_vtable stdio_ModuleVtable_634FB8;

/** Original: stdio_FilioVtable (STDIO.C @ 0x634FC8). */
extern struct stdio_filio_vtable stdio_FilioVtable_634FC8;

/** Original: stdio_Share (STDIO.C @ 0x6B90C0) -- cached @c lec_share*. */
extern struct lec_share *stdio_Share_6B90C0;

/** Original: stdio_Config (STDIO.C @ 0x6B90C4) -- cached Init @p param. */
extern void *stdio_Config_6B90C4;

#ifdef __cplusplus
}
#endif
