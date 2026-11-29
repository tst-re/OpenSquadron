/**
 * @file insane.c
 * @brief INSANE library -- umbrella-level init stub.
 *
 * The placeholder @ref insane_Init is consumed by the milestone-1
 * (since removed) insane_wrapper ping shim (P/Invoke sanity check) and by
 * @c test_insane.c. It will disappear once the app layer (milestone 11)
 * is real and exercises the engine through @ref lec_Initialize_50B720;
 * until then a no-op keeps the ABI of @c insane.dll / @c insane.lib
 * unchanged.
 *
 * Namespace prefix: insane_
 */

#include "insane/insane.h"

/**
 * @brief Placeholder umbrella init -- always returns 0.
 *
 * Not in the original binary. Module-level Init functions
 * (@c registry_InitRegistryModule_552420, etc.) are registered via the
 * LecShare module-init table instead.
 */
int insane_Init(void) {
    return 0;
}
