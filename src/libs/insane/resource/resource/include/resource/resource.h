#pragma once

/**
 * @file resource.h
 * @brief INSANE resource module -- whole-file loader registered under the
 *        @c RESOURCE=insane service, plus its @c LECMODULE=insane_resource
 *        lifecycle vtable.
 *
 * Namespace prefix: resource_
 * Original source file: RESOURCE.C (F:\\btm\\INSANE\\source\\RESOURCE)
 *
 * The resource service is the file-to-memory loader that text.c's
 * @c Startup uses for the foreignfont slot; it must be registered before
 * the SWE service stack comes up. This module is faithfully ported -- the
 * registrar, lifecycle siblings, and both Load/Free slots are real (they
 * call through the already-ported MEMORY and FILE.io service vtables).
 */

#include <lecshare/types.h>          /* struct lec_share, lec_module_vtable */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  insane_resource_vtable -- the RESOURCE=insane service interface.    */
/* ------------------------------------------------------------------ */

/**
 * @brief 2-slot RESOURCE service vtable (load whole file / free buffer).
 *
 * Slot order is binary-significant. The decomp typelib renders the
 * parameters opaquely (@c int* / @c int); the true signatures are the
 * ones reproduced here from the function bodies.
 *
 * Original: insane_resource_vtable (typelib).
 */
struct insane_resource_vtable {
    int     (__cdecl *Load_5514AD)(void **outData, int *outSize, const char *path);
    int    *(__cdecl *Free_551598)(void **dataPtr);
};
_Static_assert(sizeof(struct insane_resource_vtable) == 8, "insane_resource_vtable must be 8 bytes");

/* ------------------------------------------------------------------ */
/*  Registered vtable globals (defined in resource.c).                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Module lifecycle vtable registered under @c LECMODULE=insane_resource.
 *
 * Original: resource_ModuleVtable (RESOURCE.C @ 0x6394C8)
 */
extern struct lec_module_vtable        resource_ModuleVtable_6394C8;

/**
 * @brief RESOURCE service vtable registered under @c RESOURCE=insane.
 *
 * Original: resource_ResourceVtable (RESOURCE.C @ 0x6394D8)
 */
extern struct insane_resource_vtable   resource_ResourceVtable_6394D8;

/* ------------------------------------------------------------------ */
/*  Public API.                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialize the INSANE resource module.
 * @param share LecShare vtable.
 * @param param Module parameter (config string handle).
 * @return Always 0.
 * @details Stores @p share / @p param and registers @c LECMODULE=insane_resource and @c
 *          RESOURCE=insane.
 */
int __cdecl resource_InitResourceModule_5513A0(struct lec_share *share, void *param);

/**
 * @brief Resource-module shutdown -- unregisters RESOURCE and LECMODULE.
 * @return Result of the final UnregisterService.
 */
int resource_Shutdown_5513E1(void);

/**
 * @brief Resource-module startup -- acquires MEMORY and FILE services.
 * @return 0 on success, -1 if either service is unavailable.
 */
int resource_Startup_551407(void);

/**
 * @brief Resource-module cleanup -- releases MEMORY and FILE services.
 * @return Result of the final ReleaseService.
 */
int resource_Cleanup_551484(void);

/**
 * @brief Load an entire file into a freshly allocated buffer.
 * @param outData Output: allocated buffer with file data.
 * @param outSize Output: file size in bytes (NULL to skip).
 * @param path File path to load.
 * @return 0 on success, -103 if not found, -101 if alloc failed.
 *
 * Original: RESOURCE.C
 */
int __cdecl resource_Load_5514AD(void **outData, int *outSize, const char *path);

/**
 * @brief Free a buffer previously returned by @ref resource_Load_5514AD.
 * @param dataPtr Pointer to the buffer; set to NULL on return.
 * @return Not meaningful (callers ignore it).
 *
 * Original: RESOURCE.C
 */
int *__cdecl resource_Free_551598(void **dataPtr);

#ifdef __cplusplus
}
#endif
