/**
 * @file backdrop_jpeg.c
 * @brief JPEG-resource pipeline: load the "backdrop/<name>" JPEG,
 *        decode it tile-by-tile into HAL materials, and tear the
 *        transient resource state down again.
 *
 * Depends on the tiled JPEG decoder in ijg.lib (jpeg_LoadFromResource /
 * jpeg_lib_DecodeScanlines / jpeg_lib_FreeState / jpeg_lib_GetSize), hal (CreateMaterial /
 * UpdateMaterial),
 * gsys (Malloc / free), and the core image / id helpers.
 *
 * Original source file: backdrop.c (binary, frontend tree).
 */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "backdrop/backdrop.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "hal/material.h"
#include "hal/types.h"
#include "ijg/ijg.h"
#include "layers/types.h"

/* The binary reads the per-tile string format ("P____" / "Q_____") from
 * the .rdata constants P____PATTERN_5EAA10 / Q_FORMAT_5EAA18. */
static const char P__[]            = "P____";
static const char Q_FORMAT_5EAA18[] = "Q_____";

/* gsys thread handle (binary global @ 0x704FF0), defined as
 * game_ThreadIndex_704FF0 and resolved at the final exe link -- declared extern here to avoid a reverse layer edge
 * onto game.lib. */
extern int game_ThreadIndex_704FF0;

/* ================================================================== */
/*  LoadFromJPEG -- image-mode wrapper                                 */
/* ================================================================== */

struct backdrop *backdrop_LoadFromJPEG_427070(char    *filename,
                                              int16_t  format,
                                              int16_t  tileWidth,
                                              int16_t  tileHeight,
                                              int      flags,
                                              int      threadIndex) {
    struct backdrop_resource res;
    struct backdrop         *b;
    struct layer            *layer;
    unsigned int             i;
    int pictureWidth;
    int pictureHeight;

    b = backdrop_CreateFromImage_42792D(format, tileWidth, tileHeight, flags);
    backdrop_LoadResource_4271E9(b, &res, filename, threadIndex);
    backdrop_DecodeTiles_427766(b, &res, (uint16_t)b->tileCount);

    layer = b->layer;
    jpeg_lib_GetSize(res.resourceHandle, &pictureWidth, &pictureHeight);
    layer->xTileCount = (uint16_t)(pictureWidth / (uint16_t)tileWidth);
    layer->yTileCount = (uint16_t)(pictureHeight / (uint16_t)tileHeight);
    layer->xScale     = 1.0f;
    layer->yScale     = 1.0f;
    layer->color.r    = 0xFF;
    layer->color.g    = 0xFF;
    layer->color.b    = 0xFF;
    layer->color.a    = 0xFF;

    for (i = 0; i < (unsigned int)b->tileCount; ++i) {
        layer->layerMap[i] = (uint16_t)b->materialIds[i];
    }
    backdrop_FreeResource_4278E5(b, &res);
    return b;
}

/* ================================================================== */
/*  LoadAndDecode                                                      */
/* ================================================================== */

void backdrop_LoadAndDecode_42719F(struct backdrop *b,
                                   const char      *filename,
                                   int              threadIndex) {
    struct backdrop_resource res;

    backdrop_LoadResource_4271E9(b, &res, filename, threadIndex);
    backdrop_DecodeTiles_427766(b, &res, (uint16_t)b->tileCount);
    backdrop_FreeResource_4278E5(b, &res);
}

/* ================================================================== */
/*  LoadResource                                                       */
/* ================================================================== */

/** Guard: loads a picture or ends the program, in every configuration, with its name and the reason. */
static jpeg_lib_state *backdrop_RequirePicture(const char *path, const jpeg_load_params *params, int threadIndex)
{
    struct jpeg_load_error error;
    jpeg_lib_state *picture = jpeg_LoadFromResource_436520(path, params, &error, threadIndex);
    char message[320];

    if (picture == NULL)
    {
        snprintf(message, sizeof(message), "backdrop_LoadResource: \"%s\": %s", path, error.message);
        gsys_ReportFatalAssert(message, __FILE__, (unsigned)__LINE__);
    }

    return picture;
}

void backdrop_LoadResource_4271E9(struct backdrop          *b,
                                  struct backdrop_resource *res,
                                  const char               *filename,
                                  int                       threadIndex) {
    jpeg_load_params params;
    char             buffer[48];
    int pictureWidth;
    int pictureHeight;
    char            *mipName;
    int16_t          formatWord;
    unsigned int     mipBytes;
    int              texBytes;
    struct layer    *layer;
    unsigned int     i;

    memset(&params, 0, sizeof(params));
    params.width = (uint16_t)b->tileWidth;
    params.height = (uint16_t)b->tileHeight;
    params.format = b->image->format;

    if (b->viewWidth && b->viewHeight)
    {
        params.view_width = (uint16_t)b->viewWidth;
        params.view_height = (uint16_t)b->viewHeight;
    }

    sprintf(buffer, "backdrop/%s", filename);
    res->resourceHandle = backdrop_RequirePicture(buffer, &params, threadIndex);
    jpeg_lib_GetSize(res->resourceHandle, &pictureWidth, &pictureHeight);

    if (!b->image->width) {
        b->image->width = (uint16_t)pictureWidth;
        b->image->height = (uint16_t)pictureHeight;
        switch (b->image->format) {
        case 2: b->nibblesPerPixel = 4; break;
        case 3: b->nibblesPerPixel = 8; break;
        case 4: b->nibblesPerPixel = 1; break;
        case 5: b->nibblesPerPixel = 2; break;
        default: break;
        }
        b->tileCount = ((b->image->height + (uint16_t)b->tileHeight - 1)
                        / (uint16_t)b->tileHeight)
                     * ((b->image->width + (uint16_t)b->tileWidth - 1)
                        / (uint16_t)b->tileWidth);

        b->materialIds = (int16_t *)gsys_Malloc_5846F0(
                (unsigned int)(2 * b->tileCount), 0);
        assert(b->materialIds != NULL
               && "backdrop_LoadResource: materialIds alloc failed");

        for (i = 0; i < (unsigned int)b->tileCount; ++i) {
            b->materialIds[i] = -1;
        }

        if (!b->layer) {
            b->layer = (struct layer *)gsys_Malloc_5846F0(sizeof(struct layer), 0);
            assert(b->layer != NULL
                   && "backdrop_LoadResource: layer alloc failed");
            memset(b->layer, 0, sizeof(struct layer));
        }

        layer = b->layer;
        layer->layerMap = (uint16_t *)gsys_Malloc_5846F0(
                (unsigned int)(2 * b->tileCount), 0);
        assert(layer->layerMap != NULL
               && "backdrop_LoadResource: layerMap alloc failed");

        layer->xTileCount = (uint16_t)(pictureWidth / (uint16_t)b->tileWidth);
        layer->yTileCount = (uint16_t)(pictureHeight / (uint16_t)b->tileHeight);
        layer->xScale     = 1.0f;
        layer->yScale     = 1.0f;
        layer->color.r    = 0xFF;
        layer->color.g    = 0xFF;
        layer->color.b    = 0xFF;
        layer->color.a    = 0xFF;
    }

    strcpy(res->materialName1, P__);
    strcpy(res->materialName2, Q_FORMAT_5EAA18);
    res->materialName1[1] = (char)(b->id + 65);
    res->materialName2[1] = (char)(b->id + 65);

    memset(&res->material, 0, 0x24u);
    memset(&res->texInfo, 0, 0x34u);
    strcpy(res->material.name, res->materialName1);
    res->texInfo.name                   = res->materialName2;
    res->texInfo.width                  = b->tileWidth;
    res->texInfo.height                 = b->tileHeight;
    res->texInfo.texture_format.level = 1;
    res->texInfo.texture_format.formatWord = b->image->format;

    if ((b->data.flags & 6) != 0) {
        if ((b->data.flags & 2) != 0) {
            formatWord = res->texInfo.texture_format.formatWord;
            /* HIBYTE(formatWord) |= 8u */
            formatWord = (int16_t)((formatWord & 0x00FF)
                                   | (((formatWord >> 8) | 8u) << 8));
            res->texInfo.texture_format.formatWord = formatWord;
            /* Port change: the loader has no 4-bit grey, so this ends the program. Nothing in the game asks for it. */
            params.format = 4;
        }
        if ((b->data.flags & 4) != 0) {
            formatWord = res->texInfo.texture_format.formatWord;
            /* HIBYTE(formatWord) |= 4u */
            formatWord = (int16_t)((formatWord & 0x00FF)
                                   | (((formatWord >> 8) | 4u) << 8));
            res->texInfo.texture_format.formatWord = formatWord;
            params.format = JPEG_FORMAT_GREY8;
        }
        params.width  = (uint16_t)(b->tileWidth >> 1);
        params.height = (uint16_t)(b->tileHeight >> 1);
        res->texInfo.texture_format.alphaMapScaleExp = 1;
        mipName = backdrop_MakeMipName_4283D9(buffer);
        res->mipResourceHandle = backdrop_RequirePicture(mipName, &params, threadIndex);
    }

    texBytes = (uint16_t)b->nibblesPerPixel * (uint16_t)b->tileHeight
             * (uint16_t)b->tileWidth / 2;
    if ((b->data.flags & 6) != 0) {
        /* mipmap buffer: half-size tile at 1 byte per pixel */
        mipBytes = (uint16_t)b->tileHeight * (uint16_t)b->tileWidth / 4;
    } else {
        mipBytes = 0;
    }

    res->texInfo.data = (uint8_t *)gsys_Malloc_5846F0((unsigned int)texBytes, 0);
    assert(res->texInfo.data != NULL
           && "backdrop_LoadResource: texInfo.data alloc failed");

    if ((b->data.flags & 6) != 0) {
        res->texInfo.field_4 = (int)(intptr_t)gsys_Malloc_5846F0(mipBytes, 0);
        assert(res->texInfo.field_4 != 0
               && "backdrop_LoadResource: texInfo extra-data alloc failed");
    }
    res->tileIndex = 0;
}

/* ================================================================== */
/*  DecodeTiles                                                        */
/* ================================================================== */

void backdrop_DecodeTiles_427766(struct backdrop          *b,
                                 struct backdrop_resource *res,
                                 uint16_t                  count) {
    int16_t      material;
    unsigned int i;

    for (i = 0; i < count; ++i) {
        sprintf(&res->material.name[2], "%03ld", (long)res->tileIndex);
        sprintf(res->texInfo.name + 2, "%03ld", (long)res->tileIndex);

        jpeg_lib_DecodeScanlines_43840B(res->resourceHandle, res->texInfo.data);
        if ((b->data.flags & 6) != 0) {
            jpeg_lib_DecodeScanlines_43840B(res->mipResourceHandle,
                                            (uint8_t *)(intptr_t)res->texInfo.field_4);
        }

        if ((uint16_t)b->materialIds[res->tileIndex] == 0xFFFF) {
            material = hal_CreateMaterial_5698B0(&res->material, &res->texInfo, 0);
        } else {
            material = hal_UpdateMaterial_569A20((uint16_t)b->materialIds[res->tileIndex],
                                                 &res->material, &res->texInfo, 0);
        }
        b->materialIds[res->tileIndex] = material;
        assert((uint16_t)b->materialIds[res->tileIndex] != 0xFFFF
               && "backdrop_DecodeTiles: material create/update returned HAL_MATERR");

        b->layer->layerMap[res->tileIndex] = (uint16_t)b->materialIds[res->tileIndex];
        ++res->tileIndex;
    }
}

/* ================================================================== */
/*  FreeResource                                                       */
/* ================================================================== */

void backdrop_FreeResource_4278E5(struct backdrop          *b,
                                  struct backdrop_resource *res) {
    if ((b->data.flags & 6) != 0) {
        gsys_free_584960((void *)(intptr_t)res->texInfo.field_4);
        jpeg_lib_FreeState_436B08(res->mipResourceHandle);
    }
    gsys_free_584960(res->texInfo.data);
    jpeg_lib_FreeState_436B08(res->resourceHandle);
}

/* ================================================================== */
/*  Load -- default-thread wrapper                                     */
/* ================================================================== */

char backdrop_Load_428A77(struct backdrop *b, const char *filename) {
    backdrop_LoadAndDecode_42719F(b, filename, game_ThreadIndex_704FF0);
    return 0;
}
