#pragma once

/**
 * @file hal.h
 * @brief Umbrella header for the HAL layer -- the rendering backend
 *        interface that sits between the game's scene-graph / overlay
 *        builder and the actual graphics API (DirectDraw 4 / Direct3D 3
 *        interfaces; the Glide source in hal/glide is not linked, see
 *        docs/DEFERRED.md, D1).
 *
 * Sub-articles included via this umbrella:
 *   - @ref lifecycle.h  InitRenderer / InitState / Shutdown / display mode
 *   - @ref surface.h    Lock / Unlock / Flip + semaphores + gamma
 *   - @ref backend.h    Backend dispatch vtable + caps queries
 *   - @ref frame.h      TSC snapshots + frame-timing report
 *   - @ref state.h      Clear / dither / fog / clip-region setters
 *   - @ref hooks.h      10 ms periodic-hook registry
 *
 * Namespace prefix: hal_
 * Original source files: hal.c + hal_hook.c (binary).
 */

#include "hal/backend.h"
#include "hal/command.h"
#include "hal/convert.h"
#include "hal/debug_font.h"
#include "hal/frame.h"
#include "hal/heightmap.h"
#include "hal/hooks.h"
#include "hal/lifecycle.h"
#include "hal/lighting.h"
#include "hal/scene.h"
#include "hal/material.h"
#include "hal/state.h"
#include "hal/surface.h"
#include "hal/texture.h"
#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifdef __cplusplus
}
#endif
