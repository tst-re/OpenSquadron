#pragma once

/**
 * @file lifecycle.h
 * @brief LecShare module lifecycle -- Initialize / Shutdown / Startup /
 *        Cleanup + the @c lec_InitState helper.
 *
 * Call order during boot:
 *   lec_Initialize    -- creates LecShare, runs each module's Init
 *                        (registration-time)
 *   lec_BatchSubscribe -- wires global interface pointers (see
 *                        @ref subscribe.h)
 *   lec_Startup       -- runs each LECMODULE service's Startup slot
 *
 * Call order during shutdown:
 *   lec_Cleanup          -- runs Cleanup on started modules (reverse)
 *   lec_BatchUnsubscribe -- clears the global interface pointers
 *   lec_Shutdown         -- runs Shutdown on every LECMODULE (reverse)
 *
 * Modules are identified by service name starting with "LECMODULE".
 * Normal named services are not iterated by these entry points.
 *
 * Note: the 51-entry @c lec_ModuleInitTable_60D450 that drives
 * @ref lec_Initialize_50B720 is data owned by the application / higher
 * layers, not by lecshare.lib. @ref lec_Initialize_50B720 receives the
 * table as a parameter -- this sub-milestone ports the iteration logic
 * only.
 *
 * Namespace prefix: lec_
 * Original module: lec (source file name not recorded in the binary) -- lifecycle group
 */

#include "lecshare/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Zero the state block and store config-string pointers.
 * @param animConfig Stored as @c lec_StateBlock.animConfig.
 * @param moduleListString Stored as @c lec_StateBlock.moduleListString.
 * @details Internal helper used by @ref lec_Initialize_50B720. Safe to call on its own when the engine
 *          wants to reset LecShare without going through the full boot. Does NOT set @c initDone to 1
 *          -- the caller does that once module registration has completed.
 */
void __cdecl lec_InitState_50BAEC(char *animConfig, char *moduleListString);

/**
 * @brief Initialise the LecShare framework.
 * @param printfFunc Optional replacement printf. May be NULL.
 * @param moduleTable Null-terminated array of @c lec_module_def, may itself be NULL (no modules).
 * @param animConfig Stored (not copied) as @c lec_StateBlock.animConfig.
 * @param moduleListString Stored (not copied) as @c lec_StateBlock.moduleListString.
 * @return Pointer to @c lec_Share_632950.
 */
struct lec_share *__cdecl lec_Initialize_50B720(
    int (*printfFunc)(const char *, ...),
    struct lec_module_def *moduleTable,
    char *animConfig,
    char *moduleListString);

/**
 * @brief Call @c Shutdown on every registered LECMODULE service, in reverse registration order.
 * @return Always 0.
 * @details Iterates the service table backwards. For each non-NULL @c name whose type prefix matches
 *          "LECMODULE", invokes the slot's @c Shutdown vtable entry when non-NULL. Runs unconditionally
 *          -- failing @c Shutdown returns do not abort the sweep.
 */
int __cdecl lec_Shutdown_50B79C(void);

/**
 * @brief Call @c Startup on every registered LECMODULE service, in registration order, with rollback on
 *        the first failure.
 * @return 0 on full success, otherwise the failing module's return code.
 * @details Iterates the service table forward. On each LECMODULE-prefixed entry: - If @c Startup is
 *          NULL -> record as @c lastStartedModule, skip. - If @c Startup() returns 0 -> record as @c
 *          lastStartedModule, continue. - If @c Startup() returns non-zero -> log via the share's
 *          Printf, run @ref lec_Cleanup_50B93D to reverse-unwind already-started modules, and return
 *          the failure code.
 */
int __cdecl lec_Startup_50B840(void);

/**
 * @brief Call @c Cleanup on every LECMODULE service up to and including @c lastStartedModule, in
 *        reverse order.
 * @return 0 on success, 1 when @c lastStartedModule is NULL (nothing to do).
 * @details No-op when @c lastStartedModule is NULL (i.e. nothing was started). Used both at shutdown
 *          and as Startup's rollback path.
 *
 * Quirk: @c lastStartedModule is advanced by one row and stored back, never cleared, so a second call
 *        starts one row further on. Rows below it that were never started also get their Cleanup
 *        called.
 */
int __cdecl lec_Cleanup_50B93D(void);

#ifdef __cplusplus
}
#endif
