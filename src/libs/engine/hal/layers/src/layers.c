/**
 * @file layers.c
 * @brief Priority-sorted overlay layer pool: create, insert, remove,
 *        visibility, priority change, and render-list assembly.
 */

#include <assert.h>
#include <stdint.h>

#include "gsys/memory.h"
#include "layers/layers.h"

/* Overflow reporter sink. Declared locally rather than via an include so
 * layers.lib keeps its dependency set; resolved at the final exe link, the
 * same pattern the other leaf libraries use. */
extern void app_LogPrintf_587A50(const char *format, ...);

/* ------------------------------------------------------------------ */
/*  CreatePool                                                         */
/* ------------------------------------------------------------------ */

layers_pool *layers_CreatePool_43A5B0(const uint16_t capacity) {
    assert(capacity < LAYERS_MAX_CAPACITY && "layers_CreatePool: capacity must be < LAYERS_MAX_CAPACITY");

    layers_pool *p = (layers_pool * )gsys_Malloc_5846F0(sizeof(layers_pool), 0);
    assert(p != NULL && "layers_CreatePool: pool allocation failed");

    p->items = (layers_pool_item *)gsys_Malloc_5846F0(
            sizeof(layers_pool_item) * capacity, 0);
    assert(p->items != NULL && "layers_CreatePool: items allocation failed");

    p->count    = 0;
    p->capacity = capacity;
    return p;
}

/* ------------------------------------------------------------------ */
/*  Insert                                                             */
/* ------------------------------------------------------------------ */

void layers_Insert_43A665(layers_pool *pool, layer *layer, const uint8_t priority) {
    /* An overflow here corrupts the heap past pool->items and the damage only
     * shows up later, walking a garbage layer inside hal_EmitOverlayObject.
     * Name the pool at the point of failure so the caller can be identified,
     * and do it in both configurations -- the bare assert is compiled out of
     * Release, which is exactly where the corruption is hardest to read. */
    if (pool->count >= pool->capacity) {
        app_LogPrintf_587A50(
            "[layers] OVERFLOW pool=%p count=%u capacity=%u layer=%p priority=%u\n",
            (void *)pool, (unsigned)pool->count, (unsigned)pool->capacity,
            (void *)layer, (unsigned)priority);
    }
    assert(pool->count < pool->capacity
           && "layers_Insert: pool->count < pool->capacity");

    /* Skip duplicates -- linear scan. */
    for (uint8_t i = 0; i < (uint8_t)pool->count; ++i) {
        if (pool->items[i].layer == layer)
            return;
    }

    /* Find insertion index sorted by priority (ascending). */
    uint8_t j = 0;
    for (; j < (uint8_t)pool->count && pool->items[j].order < priority; ++j)
        ;

    /* Shift right to make room at j. */
    for (uint8_t k = (uint8_t)pool->count; k > j; --k) {
        pool->items[k].layer   = pool->items[k - 1].layer;
        pool->items[k].order   = pool->items[k - 1].order;
        pool->items[k].visible = pool->items[k - 1].visible;
    }

    pool->items[j].layer   = layer;
    pool->items[j].order   = priority;
    pool->items[j].visible = 0;
    ++pool->count;
}

/* ------------------------------------------------------------------ */
/*  Remove                                                             */
/* ------------------------------------------------------------------ */

void layers_Remove_43A806(layers_pool *pool, const layer *layer) {
    uint8_t i;

    if (!pool->count)
        return;

    /* Linear scan; count is decremented below regardless of outcome. */
    for (i = 0; i < (uint8_t)pool->count && pool->items[i].layer != layer; ++i)
        ;

    if (i != (uint8_t)pool->count) {
        for (uint8_t j = i; j < (uint8_t)(pool->count - 1); ++j) {
            pool->items[j].layer   = pool->items[j + 1].layer;
            pool->items[j].order   = pool->items[j + 1].order;
            pool->items[j].visible = pool->items[j + 1].visible;
        }
    }

    --pool->count;
}

/* ------------------------------------------------------------------ */
/*  SetVisible                                                         */
/* ------------------------------------------------------------------ */

void layers_SetVisible_43A922(const layers_pool *pool, const layer *layer, const char visible) {
    for (uint8_t i = 0; i < (uint8_t)pool->count; ++i) {
        if (pool->items[i].layer == layer) {
            pool->items[i].visible = visible;
            return;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  GetVisible                                                         */
/* ------------------------------------------------------------------ */

char layers_GetVisible_43A97D(const layers_pool *pool, const layer *layer) {
    for (uint8_t i = 0; i < (uint8_t)pool->count; ++i) {
        if (pool->items[i].layer == layer)
            return pool->items[i].visible;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  SetPriority                                                        */
/* ------------------------------------------------------------------ */

void layers_SetPriority_43A9D7(layers_pool *pool, layer *layer, const uint8_t priority) {
    for (uint8_t i = 0; i < (uint8_t)pool->count; ++i) {
        if (pool->items[i].layer == layer) {
            const char visible = pool->items[i].visible;
            layers_Remove_43A806(pool, layer);
            layers_Insert_43A665(pool, layer, priority);
            layers_SetVisible_43A922(pool, layer, visible);
            return;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  BuildRenderList                                                    */
/* ------------------------------------------------------------------ */

layer *layers_BuildRenderList_43AA6F(const layers_pool *pool) {
    /* 256 layer pointers (capacity matches uint8_t pool maximum). */
    layer **layers = (layer **)gsys_Malloc_5846F0(LAYERS_MAX_CAPACITY * sizeof(layer *), 0);
    assert(layers != NULL && "layers_BuildRenderList: layers buffer alloc failed");

    uint8_t index = 0;
    layers[0] = NULL;

    /* Collect visible layers that pass the tile and alpha filter. */
    for (uint8_t i = 0; i < (uint8_t)pool->count; ++i) {
        if (!pool->items[i].visible)
            continue;
        const layer *current = pool->items[i].layer;
        if ((current->properties & 1) != 0 && current->color.a == 0)
            continue;
        if (current->xTileCount == 0)
            continue;
        if (current->yTileCount == 0)
            continue;
        layers[index++] = pool->items[i].layer;
    }

    /* Wire forward (next) and backward (prev) render-list links. */
    for (uint8_t j = 0; j < index; ++j) {
        layer *bwd = j != 0 ? layers[j - 1] : NULL;
        layers[j]->prev = bwd;

        layer *fwd = j == (uint8_t)(index - 1) ? NULL : layers[j + 1];
        layers[j]->next = fwd;
    }

    layer *head = layers[0];
    gsys_free_584960(layers);
    return head;
}
