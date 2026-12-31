/**
 * @file backdrop_native.c
 * @brief Native-image pipeline: load "backdrop/<name>" via the data
 *        resource loader, split it into tileWidth x tileHeight tiles,
 *        and create one HAL material per tile.
 *
 * Supports 4 / 8 / 16 / 24 bpp source formats. Frees the source image
 * buffer after all materials are created.
 *
 * Depends on data (LoadPicture), hal (CreateMaterial), gsys
 * (Malloc / free), and the core id counter.
 *
 * Original source file: backdrop.c (binary, frontend tree).
 */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "backdrop/backdrop.h"
#include "data/data.h"
#include "gsys/memory.h"
#include "hal/material.h"
#include "hal/types.h"
#include "layers/types.h"

/* .rdata material-name patterns ("P____" / "Q_____"), distinct copies
 * from the JPEG path (P____PATTERN_5EADE0 / Q_FORMAT_5EADE8). */
static const char P__[]            = "P____";
static const char Q_FORMAT_5EADE8[] = "Q_____";

/* ================================================================== */
/*  CreateFromNative                                                   */
/* ================================================================== */

struct backdrop *backdrop_CreateFromNative_427CBC(const char *filename,
                                                  int16_t     tileWidth,
                                                  int16_t     tileHeight,
                                                  char        useAlpha) {
    struct backdrop    *b;
    struct layer       *layer;
    struct hal_material material;
    struct hal_tex_info texInfo;
    char                matName[8];   /* material name buffer */
    char                texName[8];   /* texInfo name buffer */
    char                buffer[64];
    const uint8_t      *pixelData;
    int                 paletteEntries;
    int16_t             materialId;
    unsigned int        i;
    unsigned int        j;
    unsigned int        tileSrcOffset;

    b = (struct backdrop *)gsys_Malloc_5846F0(sizeof(struct backdrop), 0);
    assert(b != NULL && "backdrop_CreateFromNative: backdrop alloc failed");
    memset(b, 0, sizeof(struct backdrop));

    sprintf(buffer, "backdrop/%s", filename);
    /* Guard: the picture is checked. */
    b->image = (struct backdrop_image *)data_LoadPicture(buffer, DATA_PICTURE_FORMAT_OF_FILE, tileWidth, tileHeight);
    assert(b->image != NULL && "backdrop_CreateFromNative: image load failed");

    b->data.flags  = 0;
    b->tileWidth   = tileWidth;
    b->tileHeight  = tileHeight;
    b->id          = backdrop_NextId_646220++;

    paletteEntries = 256;
    b->nibblesPerPixel = 2;
    if ((b->image->format & 0xF) == 0) {
        b->nibblesPerPixel = 1;
        paletteEntries = 16;
    }
    if ((b->image->format & 0xF) == 2) {
        b->nibblesPerPixel = 4;
    }
    if ((b->image->format & 0xF) == 3) {
        b->nibblesPerPixel = 8;
    }

    b->tileCount  = (b->image->width  + (uint16_t)b->tileWidth  - 1) / (uint16_t)b->tileWidth;
    b->tileCount *= (b->image->height + (uint16_t)b->tileHeight - 1) / (uint16_t)b->tileHeight;

    b->materialIds = (int16_t *)gsys_Malloc_5846F0(
            (unsigned int)(2 * b->tileCount), 0);
    assert(b->materialIds != NULL
           && "backdrop_CreateFromNative: materialIds alloc failed");
    for (i = 0; i < (unsigned int)b->tileCount; ++i) {
        b->materialIds[i] = -1;
    }

    layer = (struct layer *)gsys_Malloc_5846F0(sizeof(struct layer), 0);
    b->layer = layer;
    assert(b->layer != NULL && "backdrop_CreateFromNative: layer alloc failed");
    memset(b->layer, 0, sizeof(struct layer));

    b->layer->layerMap = (uint16_t *)gsys_Malloc_5846F0(
            (unsigned int)(2 * b->tileCount), 0);
    assert(b->layer->layerMap != NULL
           && "backdrop_CreateFromNative: layerMap alloc failed");

    strcpy(matName, P__);
    strcpy(texName, Q_FORMAT_5EADE8);
    matName[1] = (char)(b->id + 65);
    texName[1] = (char)(b->id + 65);

    memset(&material, 0, 0x24u);
    memset(&texInfo, 0, 0x34u);
    strcpy(material.name, matName);
    texInfo.name                   = texName;
    texInfo.width                  = b->tileWidth;
    texInfo.height                 = b->tileHeight;
    texInfo.texture_format.level = 1;
    texInfo.texture_format.formatWord =
        (int16_t)((useAlpha != 0 ? 0x2000 : 0) | b->image->format);
    /* The loaded blob is larger than the 16-byte header; the binary
     * indexes past payload[] (offset +0x0C) into the palette / pixel
     * data. Work on a byte pointer to avoid array-bounds noise. */
    texInfo.palette_offset = (int)(intptr_t)b->image->payload;

    texInfo.data = (uint8_t *)gsys_Malloc_5846F0(
            (unsigned int)((uint16_t)b->nibblesPerPixel
                           * (uint16_t)b->tileHeight
                           * (uint16_t)b->tileWidth / 2), 0);
    assert(texInfo.data != NULL
           && "backdrop_CreateFromNative: texInfo.data alloc failed");

    pixelData = (const uint8_t *)b->image->payload
              + paletteEntries * ((b->image->format < 0) + 3);
    if ((b->image->format & 0xF) == 4
        || (b->image->format & 0xF) == 5
        || (b->image->format & 0xF) == 2
        || (b->image->format & 0xF) == 3) {
        pixelData = (const uint8_t *)b->image->payload;
    }

    for (i = 0; i < (unsigned int)b->tileCount; ++i) {
        sprintf(&material.name[2], "%03ld", (long)i);
        sprintf(texInfo.name + 2, "%03ld", (long)i);

        tileSrcOffset = ((uint16_t)b->nibblesPerPixel
              * (b->image->width * (uint16_t)b->tileHeight
                     * (i / (b->image->width / (uint16_t)b->tileWidth))
                 + (uint16_t)b->tileWidth
                     * (i % (b->image->width / (uint16_t)b->tileWidth)))) >> 1;

        for (j = 0; j < (uint16_t)b->tileHeight; ++j) {
            memcpy(&texInfo.data[((uint16_t)b->nibblesPerPixel * (uint16_t)b->tileWidth * j) >> 1],
                   &pixelData[(((uint16_t)b->nibblesPerPixel * b->image->width * j) >> 1) + tileSrcOffset],
                   (size_t)((uint16_t)b->nibblesPerPixel * (uint16_t)b->tileWidth / 2));
        }

        materialId = hal_CreateMaterial_5698B0(&material, &texInfo, 1);
        layer->layerMap[i]  = (uint16_t)materialId;
        b->materialIds[i]   = (int16_t)layer->layerMap[i];
        assert((uint16_t)b->materialIds[i] != 0xFFFF
               && "backdrop_CreateFromNative: hal_CreateMaterial returned HAL_MATERR");
    }

    gsys_free_584960(texInfo.data);

    layer->xTileCount = (uint16_t)(b->image->width  / (uint16_t)b->tileWidth);
    layer->yTileCount = (uint16_t)(b->image->height / (uint16_t)b->tileHeight);
    layer->xScale     = 1.0f;
    layer->yScale     = 1.0f;
    layer->color.r    = 0xFF;
    layer->color.g    = 0xFF;
    layer->color.b    = 0xFF;
    layer->color.a    = 0xFF;

    gsys_free_584960(b->image);
    b->image = NULL;
    return b;
}
