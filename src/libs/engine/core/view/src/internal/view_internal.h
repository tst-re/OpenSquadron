#pragma once

/**
 * @file view_internal.h
 * @brief Internal declarations for the @c view module: the canonical
 *        @c hal_scene_view layout and the cross-module data/functions the
 *        frustum test reads (math projection cache, math transforms, HAL
 *        display state).
 *
 * Original source: view.c (RoguePC engine camera/frustum math).
 */

#include <stdbool.h>

#include "math/types.h"
#include "math/vec.h"
#include "math/matrix.h"
#include "hal/types.h"

#include "view/view.h"

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/view.h"           /* struct hal_scene_view */

/**
 * @brief cot(fov / 2) cache of the frustum test: the camera fov (degrees)
 *        the value was computed for, and the value. Defined in
 *        view_frustum.c, touched only by view_IsVisibleInFrustum_569100.
 */
extern float view_cachedFov_6D01D0;
extern float view_cachedCotHalfFov_6D01D4;

/**
 * @brief HAL display-mode state. Owned by hal_lifecycle.c; the frustum
 *        projection reads @c totalHeight, @c width and @c aspectRatio to
 *        correct the horizontal screen extent for the pixel aspect ratio.
 */
extern struct hal_display_state hal_DisplayState_7907E0;

#ifdef __cplusplus
}
#endif
