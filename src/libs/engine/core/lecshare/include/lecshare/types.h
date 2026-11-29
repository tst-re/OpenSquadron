#pragma once

/**
 * @file types.h
 * @brief Shared struct definitions for LecShare -- share vtable, module
 *        vtable, module init table entry, service table entry, and
 *        interface subscription entry.
 *
 * These five types are visible across the whole engine. Every consumer
 * of LecShare (INSANE, rogue, SWE, game) sees them through this header.
 * Sizes and field layouts match the original binary one-to-one
 * (verified via the H1 decompiler fix applied during milestone 3.1).
 *
 * Namespace prefix: lec_
 * Original module: lec (source file name not recorded in the binary) -- types at 0x200..0x204 in the local type
 *                              library)
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Forward declarations.                                              */
/* ------------------------------------------------------------------ */

struct lec_share;
struct lec_module_vtable;
struct lec_interface_entry;

/* ------------------------------------------------------------------ */
/*  lec_share -- the first-class LecShare vtable that every module     */
/*  receives through its Init callback.                                */
/* ------------------------------------------------------------------ */

/**
 * @brief LecShare API dispatch table.
 *
 * A single instance of this struct (the original's @c lec_Share_632950)
 * is passed to every module's Init slot. Modules keep the pointer and
 * call through the vtable for service lookup / registration / printf.
 *
 * Slot ordering is binary-significant; it matches @c lec_Share_632950's
 * initialiser exactly.
 */
struct lec_share {
    int   (__cdecl *RegisterService_50BB16)(char *name, void *func);
    int   (__cdecl *UnregisterService_50BBDE)(const char *name);
    void *(__cdecl *GetService_50BC78)(const char *serviceName, const void *fallbackConfig);
    int   (__cdecl *ReleaseService_50BDBD)(void *func);
    int   (__cdecl *BatchSubscribe_50BE26)(struct lec_interface_entry *interfaces, char *globalFallback);
    int   (__cdecl *BatchUnsubscribe_50BF15)(struct lec_interface_entry *interfaces);
    char *(__cdecl *FindService_50BFB8)(const char *typeName, int index);
    int   (__cdecl *GetObjectsOfTypeCount_50C1B2)(const char *typeName);
    int   (*Printf_50C66C)(const char *format, ...);
};

/* ------------------------------------------------------------------ */
/*  lec_module_vtable -- four-slot module lifecycle.                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Per-module lifecycle vtable registered against a service name.
 *
 * @c Init is called once during @c lec_Initialize_50B720 (via the
 * module init table); @c Shutdown during @c lec_Shutdown_50B79C;
 * @c Startup during @c lec_Startup_50B840; @c Cleanup during
 * @c lec_Cleanup_50B93D. Any slot may be NULL -- the dispatcher skips
 * missing slots.
 */
struct lec_module_vtable {
    int  (__cdecl *Init)(struct lec_share *share, void *param);
    int  (__cdecl *Shutdown)(void);
    int  (__cdecl *Startup)(void);
    void (__cdecl *Cleanup)(void);
};

/* ------------------------------------------------------------------ */
/*  lec_module_def -- entry in the boot-time init table.               */
/* ------------------------------------------------------------------ */

/**
 * @brief One row of the @c lec_ModuleInitTable_60D450.
 *
 * @c initFunc is the module's registration function (the same pointer
 * that @c lec_module_vtable.Init carries for that module).
 * @c param is passed verbatim. A NULL @c initFunc terminates the table.
 */
struct lec_module_def {
    int (__cdecl *initFunc)(struct lec_share *share, int param);
    int param;
};

/* ------------------------------------------------------------------ */
/*  lec_service_entry -- one row of the registry.                      */
/* ------------------------------------------------------------------ */

/**
 * @brief One slot in @c lec_StateBlock_6B2FF0.serviceTable.
 *
 * @c name == NULL marks a free slot. @c vtable is the opaque function
 * pointer registered via @ref lec_RegisterService_50BB16 -- cast to
 * @c lec_module_vtable* only for lifecycle entries tagged "LECMODULE".
 * @c refCount tracks active @c GetService / @c ReleaseService pairings.
 */
struct lec_service_entry {
    char                     *name;
    struct lec_module_vtable *vtable;
    int                       refCount;
};

/* ------------------------------------------------------------------ */
/*  lec_interface_entry -- one row of a BatchSubscribe table.          */
/* ------------------------------------------------------------------ */

/**
 * @brief Entry in an interface table passed to @ref lec_BatchSubscribe_50BE26.
 *
 * @c funcPtr is a pointer to a global interface slot (e.g.
 * @c &insane_Video_70860C) that Subscribe fills in. @c name is the
 * service name to look up. @c fallbackConfig is an optional per-entry
 * configuration string. Table terminator: @c funcPtr == NULL.
 */
struct lec_interface_entry {
    void **funcPtr;
    char  *name;
    char  *fallbackConfig;
};

#ifdef __cplusplus
}
#endif
