#pragma once

/**
 * @file hal_surface_internal.h
 * @brief Private layout guards + mock-surface state extern + semaphore
 *        handle externs for the HAL surface-lock primitives.
 */

#include <stddef.h>
#include <windows.h>

#include "hal/surface.h"

#ifdef __cplusplus
extern "C" {
#endif

/* -- Layout guards ---------------------------------------------------- */

_Static_assert(sizeof(struct hal_lock_info) == 28,
               "hal_lock_info size changed -- binary layout regression.");
_Static_assert(offsetof(struct hal_lock_info, pixels) == 0x00,
               "hal_lock_info.pixels must be at +0x00.");
_Static_assert(offsetof(struct hal_lock_info, width) == 0x04,
               "hal_lock_info.width must be at +0x04.");
_Static_assert(offsetof(struct hal_lock_info, height) == 0x06,
               "hal_lock_info.height must be at +0x06.");
_Static_assert(offsetof(struct hal_lock_info, stride) == 0x08,
               "hal_lock_info.stride must be at +0x08.");
_Static_assert(offsetof(struct hal_lock_info, formatFlags) == 0x0C,
               "hal_lock_info.formatFlags must be at +0x0C.");
_Static_assert(offsetof(struct hal_lock_info, bitsPerPixel) == 0x10,
               "hal_lock_info.bitsPerPixel must be at +0x10.");
_Static_assert(offsetof(struct hal_lock_info, aBits) == 0x18,
               "hal_lock_info.aBits must be at +0x18.");

/* -- Mock-surface state (private; set through hal_test_SetMockSurface). */

/**
 * @brief Cached mock-surface descriptor. Valid only when
 *        @ref hal_mock_surface_active is non-zero.
 */
extern struct hal_lock_info hal_mock_surface;

/**
 * @brief 0 = dispatch through vtable; non-zero = bypass and copy the
 *        mock descriptor into the caller's @c lockInfo.
 */
extern int hal_mock_surface_active;

/* -- Semaphore handle storage ---------------------------------------- */

/** @brief 6D0224 -- HAL render semaphore. Created by
 *  @c hal_CreateRenderSemaphore_56EBD0. Reset count 1; acts as a
 *  mutex-equivalent. */
extern HANDLE hal_RenderSemaphore_6D0224;

/** @brief 6D0228 -- flip/present semaphore. Created by
 *  @c hal_CreateFlipSemaphore_56EF50. */
extern HANDLE hal_FlipSemaphore_6D0228;

#ifdef __cplusplus
}
#endif
