#pragma once

/**
 * @file subscribe.h
 * @brief Service lookup + batch interface subscription.
 *
 * Two layers on top of the registry:
 *   - @ref lec_GetService_50BC78 resolves a service name against the
 *     currently-selected implementation variants (set via
 *     @ref lec_StateBlock_6B2FF0.moduleListString, then the per-call
 *     @p fallbackConfig, then @c lec_StateBlock.animConfig). The result
 *     is an opaque pointer (the service's registered vtable / function
 *     pointer); callers cast to the concrete vtable type.
 *   - @ref lec_BatchSubscribe_50BE26 / @ref lec_BatchUnsubscribe_50BF15
 *     populate / clear a caller-provided @c lec_interface_entry table
 *     in a single call. The common case is the main application table
 *     (e.g. @c game_LecShareInterfaces_60D320) that maps 24 service
 *     names to global vtable pointers consumed by game code.
 *
 * Also declares the LecShare API singleton @ref lec_Share_632950 that
 * @ref lec_Initialize_50B720 passes to every module's Init slot.
 *
 * Namespace prefix: lec_
 * Original module: lec (source file name not recorded in the binary) -- subscribe group
 */

#include "lecshare/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Resolve a service by name to its registered vtable / function.
 * @param serviceName Type prefix (e.g. "VIDEO").
 * @param fallbackConfig Optional per-call config string. May be NULL.
 * @return Registered vtable pointer, or NULL.
 */
void *__cdecl lec_GetService_50BC78(const char *serviceName, const char *fallbackConfig);

/**
 * @brief Populate a caller-provided interface table by calling GetService for each entry.
 * @param interfaces Null-terminated @c lec_interface_entry array.
 * @param globalFallback Optional global config fallback. May be NULL.
 * @return 0 on success, 1 on first failure.
 */
int __cdecl lec_BatchSubscribe_50BE26(struct lec_interface_entry *interfaces, char *globalFallback);

/**
 * @brief Release every non-NULL pointer in a previously-subscribed interface table (reverse order).
 * @param interfaces Null-terminated @c lec_interface_entry array.
 * @return 0 on success, 1 on first release failure.
 * @details Iterates the table backwards, calling @ref lec_ReleaseService_50BDBD on each @c *funcPtr
 *          value and then zeroing the slot. On the first ReleaseService failure the function prints via
 *          @c lec_Share_632950.Printf_50C66C (if set) and returns 1; rows before the failing one stay
 *          subscribed. An empty table also returns 1, without a message.
 */
int __cdecl lec_BatchUnsubscribe_50BF15(struct lec_interface_entry *interfaces);

/**
 * @brief LecShare API singleton passed to every module's Init slot.
 *
 * Statically initialised with the addresses of the nine public LecShare
 * entry points. @ref lec_Initialize_50B720 overwrites the
 * @c Printf_50C66C slot with the app-supplied logger.
 *
 * Original: lec_Share (@ 0x632950)
 */
extern struct lec_share lec_Share_632950;

#ifdef __cplusplus
}
#endif
