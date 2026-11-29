#pragma once

/**
 * @file hal_backend_internal.h
 * @brief Private state of the backend-dispatch vtable module.
 */

#include <stdint.h>

#include "hal/backend.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Value returned by @c hal_GetAlphaTestSupported_56B490 when the
 *  backend has no @c GetAlphaTestSupported slot; set by
 *  @c hal_test_SetAlphaTestSupported. */
extern char hal_alphaTestSupported_stub;

#ifdef __cplusplus
}
#endif
