#pragma once

/**
 * @file layers/layers.h
 * @brief Priority-sorted overlay layer pool API.
 */

#include <stdint.h>

#include "layers/types.h"

/* Exclusive upper bound on pool capacity; used in CreatePool assert and
 * BuildRenderList temp-buffer allocation. */
#define LAYERS_MAX_CAPACITY 256u

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Pool lifecycle                                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Allocate a layers pool with the given capacity.
 * @param capacity Maximum number of layers (must be < LAYERS_MAX_CAPACITY).
 * @return Pointer to the allocated pool. Asserts on allocation failure.
 * @details Allocates an 8-byte pool header and a @p capacity x 8 B slot array via @c
 *          gsys_Malloc_5846F0. @c count is initialised to 0; slots are uninitialised. Asserts @p
 *          capacity < LAYERS_MAX_CAPACITY.
 */
layers_pool *layers_CreatePool_43A5B0(uint16_t capacity);

/* ------------------------------------------------------------------ */
/*  Membership                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Insert a layer into the pool, sorted by priority (ascending).
 * @param pool Pool pointer.
 * @param layer Layer to insert.
 * @param priority Sort key (lower priorities sort earlier).
 * @details Skips insertion if @p layer already exists in the pool. New entries start with @c visible=0.
 *          Asserts @c pool->count @c < @c pool->capacity.
 */
void layers_Insert_43A665(layers_pool *pool, layer *layer, uint8_t priority);

/**
 * @brief Remove a layer from the pool by pointer.
 * @param pool Pool pointer.
 * @param layer Layer to remove.
 * @details Linear scan; if @p layer is found, shifts remaining slots left to fill the gap. Always
 *          decrements @c count when the pool is non-empty, regardless of whether @p layer was present.
 *          True no-op only when @c count == 0.
 */
void layers_Remove_43A806(layers_pool *pool, const layer *layer);

/* ------------------------------------------------------------------ */
/*  Visibility                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the visibility flag of a layer in the pool.
 *
 * No-op if @p layer is not present.
 *
 * @param pool    Pool pointer.
 * @param layer   Layer to update.
 * @param visible 0 = hide, non-zero = show.
 */
void layers_SetVisible_43A922(const layers_pool *pool, const layer *layer, char visible);

/**
 * @brief Query the visibility flag of a layer in the pool.
 *
 * @param pool  Pool pointer.
 * @param layer Layer to query.
 * @return Visibility flag, or 0 if @p layer is not in @p pool.
 */
char layers_GetVisible_43A97D(const layers_pool *pool, const layer *layer);

/**
 * @brief Change the priority of a layer already in the pool.
 * @param pool Pool pointer.
 * @param layer Layer to reposition.
 * @param priority New sort key.
 * @details Saves the layer's visibility, removes it, re-inserts with @p priority, then restores
 *          visibility. No-op if @p layer is not present.
 */
void layers_SetPriority_43A9D7(layers_pool *pool, layer *layer, uint8_t priority);

/* ------------------------------------------------------------------ */
/*  Render-list assembly                                               */
/* ------------------------------------------------------------------ */

/**
 * @brief Build a doubly-linked render list of the visible layers.
 * @param pool Pool to iterate.
 * @return Head of the doubly-linked render list, or NULL if empty.
 * @details Iterates @p pool in priority order, collecting layers that satisfy: - @c visible != 0 in the
 *          pool slot - @c (properties @c & @c 1) @c == @c 0 OR @c color.a @c != @c 0 (opaque OR has
 *          visible alpha) - @c xTileCount @c != @c 0 - @c yTileCount @c != @c 0
 *          Each surviving layer's @c next is rewritten as the forward link and @c prev as the backward
 *          link (see @c struct @c layer). Allocates a @c LAYERS_MAX_CAPACITY x @c sizeof(layer*)
 *          temporary buffer; freed before return.
 */
layer *layers_BuildRenderList_43AA6F(const layers_pool *pool);

#ifdef __cplusplus
}
#endif
