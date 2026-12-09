#pragma once

/**
 * @file d3d/backend.h
 * @brief Public entry point for the D3D backend library.
 *
 * A backend populates a @ref hal_backend_vtable from
 * @c hal/backend.h and publishes it via @c hal_install_backend.
 * D3D is the only backend built; the Glide source in @c hal/glide
 * is not linked (see docs/DEFERRED.md, D1).
 *
 * The backend covers display mode (DirectDraw 4 + D3D3 device +
 * surface + viewport lifecycle), textures and palettes (25 d3d
 * converter variants + 4 HAL gap-fill converters), render state
 * (fog / z-func / alpha-blend), and command dispatch and geometry
 * (opcode switch + triangle / quad / billboard / heightmap variants
 * + clip + clear).
 *
 * @c d3d_Init is the single install point: it publishes the
 * backend vtable via @c hal_install_backend and returns. The
 * device + surface + viewport bring-up lives in
 * @c d3d_InitRenderer_57C1A0 (reached through the vtable from
 * @c hal_InitRenderer_56EB10).
 */

#include "hal/backend.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief D3D backend vtable singleton. All slots populated.
 *        Published as the active backend by @ref d3d_Init
 *        via @c hal_install_backend.
 *
 * Defined in @c src/d3d_backend.c.
 */
extern const struct hal_backend_vtable d3d_backend_vtable_g;

/**
 * @brief Install @ref d3d_backend_vtable_g as the active HAL
 *        backend.
 *
 * Call once from the app layer (@c main.c WinMain) before any
 * HAL call. Subsequent HAL lifecycle / frame calls dispatch
 * through the vtable into the ported @c d3d_* / @c dd_* functions.
 *
 * Idempotent: a second call re-assigns the same pointer and has
 * no other side effects.
 *
 * @return 1 (always succeeds; the install is a single pointer
 *         assignment).
 */
char d3d_Init(void);

#ifdef __cplusplus
}
#endif
