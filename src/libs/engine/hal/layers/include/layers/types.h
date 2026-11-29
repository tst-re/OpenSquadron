#pragma once

/**
 * @file layers/types.h
 * @brief Public types for the priority-sorted overlay layer pool.
 */

#include <stddef.h>
#include <stdint.h>

#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Forward typedef for the backdrop type (defined in backdrop.lib). */
typedef struct backdrop backdrop;

/* ------------------------------------------------------------------ */
/*  layer_tile_offset (4 B)                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Per-tile pixel offset relative to the layer's grid origin.
 *
 * Used by fonts for proportional glyph spacing; for backdrops all
 * tiles share a uniform stride and this array is unused.
 */
typedef struct layer_tile_offset {
    int16_t x;  /**< +0x00. */
    int16_t y;  /**< +0x02. */
} layer_tile_offset;

/* ------------------------------------------------------------------ */
/*  layer (0x30 B)                                                    */
/* ------------------------------------------------------------------ */

/**
 * @brief Single renderable 2D object -- a grid of tiles, each
 *        referencing a 16-bit material ID via @c layerMap.
 *
 * @c next (+0x00) and @c prev (+0x04) link the layer into a render list:
 * @c layers_BuildRenderList_43AA6F rewrites both every frame, and the HUD
 * code splices its layers in front of @c camera->overlayPass1. The HAL
 * overlay emitter walks the list forward through @c next.
 */
typedef struct layer {
    struct layer              *next;       /**< +0x00: forward render-list link. */
    struct layer              *prev;       /**< +0x04: backward render-list link. */
    uint16_t                   xTileCount; /**< +0x08. */
    uint16_t                   yTileCount; /**< +0x0A. */
    uint16_t                  *layerMap;   /**< +0x0C: xTileCount * yTileCount material IDs. */
    layer_tile_offset         *offsets;    /**< +0x10: per-tile pixel offsets (NULL = uniform stride). */
    int                        properties; /**< +0x14: hal_layer_flags bit mask; bit 0 makes BuildRenderList drop the layer when color.a == 0. */
    float                      left;       /**< +0x18: screen-space X (relative to viewport centre). */
    float                      top;        /**< +0x1C: screen-space Y. */
    float                      zOffset;    /**< +0x20: depth value consumed by the HAL overlay emitter. */
    float                      xScale;     /**< +0x24: 1.0 = native. */
    float                      yScale;     /**< +0x28. */
    struct hal_color_rgba      color;      /**< +0x2C: 4 B RGBA. */
} layer;

/* ------------------------------------------------------------------ */
/*  layers_pool_item (8 B)                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Pool slot: layer pointer, sort priority, and visibility flag.
 */
typedef struct layers_pool_item {
    layer   *layer;    /**< +0x00. */
    uint8_t  order;    /**< +0x04: sort key (ascending). */
    char     visible;  /**< +0x05: 1 = drawn, 0 = hidden. */
    int16_t  pad_06;   /**< +0x06: alignment pad, never read or written. */
} layers_pool_item;

/* ------------------------------------------------------------------ */
/*  layers_pool (8 B)                                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Container managing a sorted array of layers with visibility.
 *
 * @c capacity is fixed at construction (max 255 -- @c CreatePool
 * asserts); @c count grows on @c Insert and shrinks on @c Remove.
 */
typedef struct layers_pool {
    layers_pool_item *items;    /**< +0x00: capacity x 8 B array. */
    uint16_t          count;    /**< +0x04: active items. */
    uint16_t          capacity; /**< +0x06: max items. */
} layers_pool;

_Static_assert(sizeof(layer) == 0x30, "layer size");
_Static_assert(offsetof(layer, zOffset) == 0x20, "layer.zOffset");
_Static_assert(offsetof(layer, properties) == 0x14, "layer.properties");
_Static_assert(offsetof(layer, color) == 0x2C, "layer.color");
_Static_assert(sizeof(layers_pool_item) == 8, "layers_pool_item size");
_Static_assert(offsetof(layers_pool_item, visible) == 5, "layers_pool_item.visible");
_Static_assert(offsetof(layers_pool_item, pad_06) == 6, "layers_pool_item.pad_06");
_Static_assert(sizeof(layers_pool) == 8, "layers_pool size");
_Static_assert(offsetof(layers_pool, capacity) == 6, "layers_pool.capacity");

#ifdef __cplusplus
}
#endif
