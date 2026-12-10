/**
 * @file insane.c
 * @brief INSANE library -- umbrella-level init stub.
 *
 * @ref insane_Init is a no-op placeholder with no callers; the engine is
 * brought up through @ref lec_Initialize_50B720.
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
