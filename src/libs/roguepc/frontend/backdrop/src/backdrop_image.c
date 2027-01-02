/**
 * @file backdrop_image.c
 * @brief Image-base allocation: @c CreateFromImage allocates the
 *        backdrop + image-descriptor pair (no tile grid),
 *        @c CreateFromImageEx adds a full tile grid + layer
 *        + materialIds[] over a pre-supplied raw buffer.
 *
 * Self-contained TU: depends only on gsys (Malloc) and the
 * @c backdrop_NextId_646220 counter from backdrop_core.c. No HAL,
 * jpeg, layers, or data callees here.
 *
 * Original source file: backdrop.c (binary, frontend tree).
 */

#include <assert.h>
#include <stdint.h>
#include <string.h>

#include "backdrop/backdrop.h"
#include "gsys/memory.h"
#include "layers/types.h"

/* ================================================================== */
/*  CreateFromImage -- allocate base backdrop + image desc             */
/* ================================================================== */

struct backdrop *backdrop_CreateFromImage_42792D(int16_t  format,
                                                 int16_t  tileWidth,
                                                 int16_t  tileHeight,
                                                 int      flags) {
    struct backdrop *b;

    b = (struct backdrop *)gsys_Malloc_5846F0(sizeof(struct backdrop), 0);
    assert(b != NULL && "backdrop_CreateFromImage: backdrop alloc failed");
    memset(b, 0, sizeof(*b));

    b->image = (struct backdrop_image *)gsys_Malloc_5846F0(
            sizeof(struct backdrop_image), 0);
    assert(b->image != NULL && "backdrop_CreateFromImage: image alloc failed");
    memset(b->image, 0, sizeof(*b->image));

    /* Port change: pictures keep 8 bits for each color. All callers ask for 5, as the original. */
    b->image->format = format == BACKDROP_FORMAT_RGB555 ? BACKDROP_FORMAT_RGB24 : format;
    b->data.flags    = flags;
    b->tileWidth     = tileWidth;
    b->tileHeight    = tileHeight;
    b->id            = backdrop_NextId_646220++;
    return b;
}

/* ================================================================== */
/*  CreateFromImageEx -- + tile grid + materialIds + layer             */
/* ================================================================== */

struct backdrop *backdrop_CreateFromImageEx_4279F6(struct backdrop *srcTemplate,
                                                   uint16_t         imageWidth,
                                                   uint16_t         imageHeight,
                                                   int              flags,
                                                   int16_t          viewWidth,
                                                   int16_t          viewHeight) {
    struct backdrop *b;
    struct layer    *layer;

    b = backdrop_CreateFromImage_42792D(srcTemplate->image->format,
                                        srcTemplate->tileWidth,
                                        srcTemplate->tileHeight,
                                        flags);
    /* Inherit template id; "free" the slot taken by CreateFromImage's
     * counter increment. materialIds is left uninitialised below, as in
     * the original (CopyTilesFromSlice fills it). */
    --backdrop_NextId_646220;
    b->id              = srcTemplate->id;
    b->image->width    = imageWidth;
    b->image->height   = imageHeight;
    b->viewWidth       = viewWidth;
    b->viewHeight      = viewHeight;

    switch (b->image->format) {
    case 2: b->nibblesPerPixel = 4; break;
    case 3: b->nibblesPerPixel = 8; break;
    case 4: b->nibblesPerPixel = 1; break;
    case 5: b->nibblesPerPixel = 2; break;
    default: break;
    }

    b->tileCount = ((b->image->height + (uint16_t)b->tileHeight - 1)
                    / (uint16_t)b->tileHeight)
                 * ((b->image->width  + (uint16_t)b->tileWidth  - 1)
                    / (uint16_t)b->tileWidth);

    b->materialIds = (int16_t *)gsys_Malloc_5846F0(
            (unsigned int)(2 * b->tileCount), 0);
    assert(b->materialIds != NULL
           && "backdrop_CreateFromImageEx: materialIds alloc failed");

    b->layer = (struct layer *)gsys_Malloc_5846F0(sizeof(struct layer), 0);
    assert(b->layer != NULL
           && "backdrop_CreateFromImageEx: layer alloc failed");
    memset(b->layer, 0, sizeof(*b->layer));
    layer = b->layer;

    layer->layerMap = (uint16_t *)gsys_Malloc_5846F0(
            (unsigned int)(2 * b->tileCount), 0);
    assert(layer->layerMap != NULL
           && "backdrop_CreateFromImageEx: layerMap alloc failed");

    layer->xTileCount = (uint16_t)(imageWidth  / (uint16_t)b->tileWidth);
    layer->yTileCount = (uint16_t)(imageHeight / (uint16_t)b->tileHeight);
    layer->xScale     = 1.0f;
    layer->yScale     = 1.0f;
    layer->color.r    = 0xFF;
    layer->color.g    = 0xFF;
    layer->color.b    = 0xFF;
    layer->color.a    = 0xFF;
    return b;
}
