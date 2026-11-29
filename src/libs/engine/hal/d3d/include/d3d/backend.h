#pragma once

/**
 * @file d3d/backend.h
 * @brief Public entry point for the D3D backend library.
 *
 * The D3D backend is a peer of (a hypothetical future) Glide
 * backend. Both would populate a @ref hal_backend_vtable from
 * @c hal/backend.h and publish it via @c hal_install_backend.
 *
 * M8 shipped across five sub-milestones:
 *   - M8.1 Infrastructure + Display Mode (DirectDraw 4 + D3D3
 *     device + surface + viewport lifecycle) + 7 vtable slots.
 *   - M8.2 Textures + Palettes + 25 d3d converter variants +
 *     4 HAL gap-fill converters; 9 more vtable slots (16/19).
 *   - M8.3a Render State (fog / z-func / alpha-blend); +1 slot
 *     (17/19).
 *   - M8.3b Dispatch + Geometry (opcode switch + triangle / quad /
 *     billboard / heightmap variants + clip + clear); final +2
 *     slots (19/19).
 *   - M8.4 Integration -- wires @ref d3d_Init into the app boot
 *     path and closes M8.
 *
 * @c d3d_Init is the single install seam: it publishes the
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
 * @brief D3D backend vtable singleton. All 19 slots populated
 *        (M8.3b). Published as the active backend by @ref d3d_Init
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
