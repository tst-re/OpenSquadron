#pragma once

/**
 * @file view.h
 * @brief Full @c struct @c hal_scene_view layout, separated from
 *        @c hal/scene.h so consumers that only need a forward-decl
 *        do not pay the @c math/types.h transitive include.
 *
 * Promoted from the private @c hal_command_internal.h to a public
 * header; @c backdrop_Init_428856 needs to read @c viewportWidth / @c viewportHeight directly.
 *
 * Original source: typelib index 487 for @c hal_scene_view.
 */

#include "math/types.h"     /* struct math_matrix4x3 (matrix field) */

#ifdef __cplusplus
extern "C" {
#endif

/* Forward decls -- full definitions live elsewhere. */
struct hal_scene_node;
struct layer;

/**
 * @brief Per-frame view configuration: scene root + light list +
 *        overlay heads + viewport offsets + projection params +
 *        world->view matrix.
 *
 * Original: hal_scene_view (typelib index 487).
 */
struct hal_scene_view {
    struct hal_scene_node *sceneRoot;       /**< +0x00. */
    void                  *lightList;       /**< +0x04. */
    struct layer          *overlayPass1;    /**< +0x08. */
    struct layer          *overlayPass0;    /**< +0x0C. */
    int                    viewportWidth;   /**< +0x10 viewport width in pixels. */
    int                    viewportHeight;  /**< +0x14 viewport height in pixels. */
    int                    centerX;         /**< +0x18: viewport centre X in pixels. */
    int                    centerY;         /**< +0x1C: viewport centre Y in pixels. */
    float                  fov;             /**< +0x20. */
    float                  nearClip;        /**< +0x24. */
    float                  farClip;         /**< +0x28. */
    struct math_matrix4x3  matrix;          /**< +0x2C, 48 B. */
};
_Static_assert(sizeof(struct hal_scene_view) == 92, "hal_scene_view must be 92 bytes");

/**
 * @brief Baked world->view->projection matrix used by the geometry
 *        transform path. Original: 0x6D18B0.
 *
 * Storage in @c hal_command_emit.c. Written by the command builder,
 * read by the backend geometry transformer (d3d.lib).
 */
extern struct math_matrix4x4 d3d_WorldViewProjMatrix_6D18B0;

/**
 * @brief Pointer to the active view->projection matrix. Original:
 *        0x6D151C. Storage in @c hal_command_emit.c.
 */
extern struct math_matrix4x4 *d3d_ViewProjMatrix_6D151C;

#ifdef __cplusplus
}
#endif
