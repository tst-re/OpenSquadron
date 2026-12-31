/**
 * @file fonts_resource.c
 * @brief Resource-loading entries: @c LoadDefinition (font textures +
 *        per-char solid+alpha materials + mipmap chain) +
 *        @c LoadFxMaterials (FX-glyph textures for control chars 1..6).
 *
 * Bodies use @c data.lib (resource I/O) + @c game.lib (thread /
 * resource-id globals). Faithful ports of
 * the binary at @c 0x432E5A + @c 0x4339A3.
 *
 * Original source file: fonts.c (binary, frontend tree).
 */

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "data/data.h"
#include "fonts/fonts.h"
#include "fonts/types.h"
#include "game/game.h"
#include "gsys/memory.h"
#include "gsys/resource.h"
#include "hal/material.h"
#include "hal/types.h"

/* Static FX texture-name table at binary @ 0x5EEA40. Reused by
 * fonts_LoadFxMaterials per-iteration to build the "fonts/<name>"
 * resource path. */
char *fonts_fxTextureNames_5EEA40[6] = {
    "yellow_bnt", "m_bronze", "m_silver", "m_gold", "tm", "r"};

/* Mutable scratch buffers at binary @ 0x5EFD04 / @ 0x5EFD0C / @ 0x5F0078,
 * each initialised to "___" and then per-call mutated to "X<i>A" / "X<i>S"
 * (fxMaterials) or "<letter[0]><letter[i]><'S'|'A'>" (LoadDefinition).
 * Kept at file scope to match the binary's .data residency; not exposed
 * via fonts.h (callers do not introspect them). */
char DASH_TEMPLATE_5EFD04[4]       = "___";
char fonts_dashTemplate_5EFD0C[4]  = "___";
char fonts_dashTemplate_5F0078[4]  = "___";

/* Bytes of a glyph in the file of a mipmap level: two pixels in a byte, each level half as large as the one before. */
static unsigned int fonts_GetGlyphSize(const struct font_definition *f, unsigned int level)
{
    return f->lineHeight * (((uint16_t)f->xSize / (1u << level) + 1) >> 1) / (1u << level);
}

/* Loads the file of a mipmap level. NULL when a level after the first has none. */
static struct data_bitmap_header *fonts_LoadLevel(const struct font_definition *f, unsigned int level)
{
    char path[64];
    char mipmapSuffix[8] = "";
    void *data;
    int fileSize;
    enum gsys_load_file_result result;

    if (level != 0)
    {
        sprintf(mipmapSuffix, "_mm%u", level);
    }

    sprintf(path, "fonts/%s%s", f->name, mipmapSuffix);

    /* Port change: one call loads the file. The original takes the length from any package, the content from "data". */
    result = gsys_LoadFile(game_ThreadIndex_704FF0, game_DataResourceId_7051F0, path, 0, &data, &fileSize);

    if (result == GSYS_LOAD_FILE_NOT_FOUND && level != 0)
    {
        return NULL;
    }

    if (result != GSYS_LOAD_FILE_OK)
    {
        data_EndForBadFile(path, gsys_GetLoadFileResultText(result));
    }

    /* Guard: a file that does not have all glyphs of the font. */
    if ((unsigned int)fileSize < sizeof(struct data_bitmap_header) + f->count * fonts_GetGlyphSize(f, level))
    {
        data_EndForBadFile(path, "too short for its font");
    }

    return data;
}

void fonts_LoadDefinition_432E5A(struct layers_pool *layersPool,
                                 uint16_t            fontId,
                                 uint16_t            numLayers,
                                 uint16_t            poolSize) {
    int16_t                 solidMatId;
    int16_t                 alphaMatId;
    struct layer           *l;
    uint16_t                row;
    uint16_t                charWidth;
    uint16_t                alignedWidth;
    uint8_t                 mipmapCount;   /* binary writes only AL */
    unsigned int            j;
    struct hal_tex_info     texInfo;
    unsigned int            i;
    struct font_definition *f;
    struct hal_material     material;
    struct data_bitmap_header *fontMem[8];   /* one file buffer per mipmap level */

    mipmapCount         = 0;
    material.type        = 1;
    material.index       = 0;
    material.ambient  = 1.0f;
    material.diffuse   = 1.0f;
    material.specular        = 0;
    material.shininess     = 0;
    material.field_11    = 0;
    material.field_13    = 0;
    /* Binary @ 0x432E78 stores byte 1 of DASH_TEMPLATE_5EFD04 (= '_')
     * into the upper byte of CX before fontId goes into the lower byte.
     * That upper byte is dead -- fonts_BuildMapping reads only the
     * lower byte. */
    strcpy(material.name, "___");
    memset(&material.name[4], 0, 12);
    memset(&texInfo, 0, 36);
    texInfo.name                  = (char *)&fonts_dashTemplate_5EFD0C;
    texInfo.width                 = 0;
    texInfo.height                = 0;
    texInfo.texture_format.level = 1;
    texInfo.texture_format.alphaMapScaleExp = 0;
    texInfo.texture_format.formatWord = 4;
    texInfo.transparentColorR    = 0;
    texInfo.transparentColorG    = 0;
    texInfo.transparentColorB    = 0;
    texInfo.transparentColorA              = 0;
    assert(fontId < 12u && "fonts_LoadDefinition: fontId < FONTS_MAX_FONTS");
    f = fonts_Definitions_5EF920[fontId];
    fonts_BuildMapping_4338D7((uint8_t)fontId);
    f->materialIdsSolid = (uint16_t *)gsys_Malloc_5846F0(2u * f->count, 0);
    f->materialIdsAlpha = (uint16_t *)gsys_Malloc_5846F0(2u * f->count, 0);
    assert(f->materialIdsSolid && f->materialIdsAlpha
           && "fonts_LoadDefinition: materialIds alloc failed");
    for (i = 0; i < 8; ++i) {
        fontMem[i] = NULL;
    }
    for (i = 0; i < f->mipmapLevels && i < 8; ++i)
    {
        fontMem[i] = fonts_LoadLevel(f, i);

        if (fontMem[i] == NULL)
        {
            break;
        }

        mipmapCount = (uint8_t)(i + 1);
    }

    texInfo.transparentColorR = fontMem[0]->transparentR;
    texInfo.transparentColorG = fontMem[0]->transparentG;
    texInfo.transparentColorB = fontMem[0]->transparentB;
    texInfo.height             = (int16_t)f->ySize;
    *texInfo.name              = f->letter[0];
    material.name[0]           = f->letter[0];
    for (i = 0; i < f->count; ++i) {
        material.name[1] = (char)f->letters[i];
        texInfo.name[1]  = (char)f->letters[i];
        for (j = 0; j < mipmapCount; ++j) {
            *((uint32_t *)&texInfo.data + j) =
                (uint32_t)(uintptr_t)&data_bitmap_header_pixels(fontMem[j])[i * fonts_GetGlyphSize(f, j)];
        }
        if (mipmapCount != 1 || fontId == 3) {
            texInfo.width = (int16_t)f->xSize;
        } else {
            charWidth = f->charWidths[i];
            if (!fontId || fontId == 5) {
                charWidth = (uint16_t)(charWidth + 3);
                if ((int)charWidth > (int)(uint16_t)f->xSize) {
                    charWidth = (uint16_t)f->xSize;
                }
            }
            alignedWidth = (uint16_t)((charWidth + 1) & 0xFFFE);
            for (row = 0; row < (uint16_t)f->ySize; ++row) {
                /* Port change: memmove, because source and target can overlap. The original uses memcpy. */
                memmove(&texInfo.data[alignedWidth * row / 2], &texInfo.data[(uint16_t)f->xSize * row / 2],
                        alignedWidth / 2u);
            }
            texInfo.width = (int16_t)alignedWidth;
        }
        texInfo.texture_format.level = (char)mipmapCount;
        if (f->hasSolid == 1) {
            material.name[2] = 'S';
            texInfo.name[2] = 'S';
            texInfo.texture_format.formatWord = 16388;   /* 0x4004 */
            solidMatId = hal_CreateMaterial_5698B0(&material, &texInfo, 0);
            f->materialIdsSolid[i] = (uint16_t)solidMatId;
            assert(f->materialIdsSolid[i] != 0xFFFFu
                   && "fonts_LoadDefinition: materialIdsSolid != HAL_MATERR");
        } else {
            f->materialIdsSolid[i] = (uint16_t)-1;
        }
        if (f->hasAlpha == 1) {
            material.name[2] = 'A';
            texInfo.name[2] = 'A';
            texInfo.texture_format.formatWord = 8196;    /* 0x2004 */
            alphaMatId = hal_CreateMaterial_5698B0(&material, &texInfo, 0);
            f->materialIdsAlpha[i] = (uint16_t)alphaMatId;
            assert(f->materialIdsAlpha[i] != 0xFFFFu
                   && "fonts_LoadDefinition: materialIdsAlpha != HAL_MATERR");
        } else {
            f->materialIdsAlpha[i] = (uint16_t)-1;
        }
    }
    for (i = 0; i < 8; ++i) {
        if (fontMem[i]) {
            gsys_free_584960(fontMem[i]);
            fontMem[i] = NULL;
        }
    }
    for (i = 0; i < 0x14u; ++i) {
        f->layerIsSolid[i] = 1;
        f->layers[i]     = NULL;
    }
    assert(numLayers <= 0x14u
           && "fonts_LoadDefinition: numLayers <= FONTS_MAX_LAYERS_PER_FONT");
    for (i = 0; i < numLayers; ++i) {
        f->layers[i] = (struct layer *)gsys_Malloc_5846F0(0x30u, 0);
        assert(f->layers[i] && "fonts_LoadDefinition: layer alloc failed");
    }
    for (i = 0; i < numLayers; ++i) {
        l = f->layers[i];
        memset(l, 0, sizeof(struct layer));
        l->yTileCount = 1;
        l->xTileCount = 1;
        l->xScale     = 1.0f;
        l->yScale     = 1.0f;
        l->properties = 18;
        l->color.r    = (uint8_t)-1;
        l->color.g    = (uint8_t)-1;
        l->color.b    = (uint8_t)-1;
        l->color.a    = (uint8_t)-1;
    }
    f->maxLayers     = numLayers;
    f->activeLayers  = 0;
    f->layersPool    = layersPool;
    f->tabStops      = NULL;
    f->poolCapacity  = poolSize;
    f->offsetPool    = (struct layer_tile_offset *)gsys_Malloc_5846F0((unsigned int)numLayers * 4u * poolSize, 0);
    f->materialPool  = (uint16_t *)gsys_Malloc_5846F0((unsigned int)numLayers * 2u * poolSize, 0);
    assert(f->offsetPool && "fonts_LoadDefinition: offsetPool alloc failed");
    assert(f->materialPool && "fonts_LoadDefinition: materialPool alloc failed");
    f->useSolid = f->hasSolid;
}

void fonts_LoadFxMaterials_4339A3(char alphaOnly) {
    int16_t             alphaMatId;
    int16_t             solidMatId;
    struct hal_tex_info texInfo;
    unsigned int        i;
    char                path[64];
    struct data_bitmap_header *image;
    struct hal_material material;

    material.type        = 1;
    material.index       = 0;
    material.ambient  = 1.0f;
    material.diffuse   = 1.0f;
    material.specular        = 0;
    material.shininess     = 0;
    material.field_11    = 0;
    material.field_13    = 0;
    strcpy(material.name, "___");
    memset(&material.name[4], 0, 12);
    memset(&texInfo, 0, 36);
    texInfo.name                  = (char *)&fonts_dashTemplate_5F0078;
    texInfo.width                 = 0;
    texInfo.height                = 0;
    texInfo.texture_format.level = 1;
    texInfo.texture_format.alphaMapScaleExp = 0;
    texInfo.texture_format.formatWord = 0;
    texInfo.transparentColorR    = 0;
    texInfo.transparentColorG    = 0;
    texInfo.transparentColorB    = 0;
    texInfo.transparentColorA              = 0;
    for (i = 0; i < 6; ++i) {
        sprintf(path, "fonts/%s", fonts_fxTextureNames_5EEA40[i]);
        /* Guard: the picture is checked. Its pixels are read as ARGB1555, whatever its header says. */
        image = (struct data_bitmap_header *)data_LoadPicture(path, 0x8002, 1, 1);
        assert(image && "fonts_LoadFxMaterials: image load failed");
        texInfo.transparentColorR = image->transparentR;
        texInfo.transparentColorG = image->transparentG;
        texInfo.transparentColorB = image->transparentB;
        texInfo.width  = (int16_t)image->width;
        texInfo.height = (int16_t)image->height;
        *texInfo.name    = 88;             /* 'X' */
        texInfo.name[1]  = (char)(i + 48); /* '0' + i */
        material.name[0] = 88;
        material.name[1] = (char)(i + 48);
        texInfo.data     = data_bitmap_header_pixels(image);
        material.name[2]               = 65;       /* 'A' */
        texInfo.name[2]                = 65;
        texInfo.texture_format.formatWord = -32766;   /* 0x8002 (signed) */
        alphaMatId = hal_CreateMaterial_5698B0(&material, &texInfo, 0);
        fonts_fxMatIdsAlpha_6477C8[i] = (uint16_t)alphaMatId;
        assert(fonts_fxMatIdsAlpha_6477C8[i] != 0xFFFFu
               && "fonts_LoadFxMaterials: matIdsAlpha != HAL_MATERR");
        if (alphaOnly) {
            fonts_fxMatIdsSolid_6477D8[i] = (int16_t)fonts_fxMatIdsAlpha_6477C8[i];
        } else {
            material.name[2]               = 83;     /* 'S' */
            texInfo.name[2]                = 83;
            texInfo.texture_format.formatWord = 16386;  /* 0x4002 */
            solidMatId = hal_CreateMaterial_5698B0(&material, &texInfo, 0);
            fonts_fxMatIdsSolid_6477D8[i] = solidMatId;
            assert((uint16_t)fonts_fxMatIdsSolid_6477D8[i] != 0xFFFFu
                   && "fonts_LoadFxMaterials: matIdsSolid != HAL_MATERR");
        }
        gsys_free_584960(image);
    }
}
