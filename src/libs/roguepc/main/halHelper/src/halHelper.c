/**
 * @file halHelper.c
 * @brief Texture-resource -> HAL material loaders.
 *
 * Ports of the four helpers of hal_helper.c. The file is loaded and
 * checked by halHelper_LoadTexChunks, which is not in the original.
 * Each resource chunk is laid out as
 * { uint32 chunkSize; hal_tex_info texInfo; pixelData }; the tex_info
 * begins 4 bytes past the buffer origin. Byte offsets in the binary's
 * pointer arithmetic map to the hal_tex_info typed fields:
 *   +0x28 (data+0x2C) width          -- tex_info->width
 *   +0x2A (data+0x2E) height         -- tex_info->height
 *   +0x2E (data+0x32) formatWord     -- tex_info->texture_format.formatWord
 *   +0x24 (data+0x28) name pointer   -- tex_info->name
 *   +0x00 (data+0x04) mip/data ptr   -- tex_info->data
 *
 * Cross-namespace reads on game_ThreadIndex_704FF0 +
 * game_DataResourceId_7051F0 (game/gsys).
 *
 * Original source file: D:\Scoundrel\Code\RoguePC\src\main\hal_helper.c.
 * tex_info->palette_offset is the palette pointer slot relocated by the fixup.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "halHelper/halHelper.h"
#include "halHelper/texture_check.h"
#include "internal/halHelper_internal.h"

#include "data/data.h"
#include "game/game.h"
#include "gsys/log.h"      /* gsys_ReportFatalAssert */
#include "gsys/memory.h"
#include "gsys/resource.h"
#include "hal/material.h"
#include "hal/types.h"
#include "object/hmt.h"

static const char HAL_HELPER_C_5F8E14[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\hal_helper.c";
static const char MATERIALS_NEQ_NULL_5F8E44[] = "Materials != NULL";

_Static_assert(sizeof(struct hal_tex_info) == 52, "hal_tex_info must be 52 bytes");
_Static_assert(sizeof(struct hal_material) == 36, "hal_material must be 36 bytes");

/* ------------------------------------------------------------------ */
/*  0x46C2D0                                                          */
/* ------------------------------------------------------------------ */

void __cdecl halHelper_FixupTexInfoPointers_46C2D0(struct hal_tex_info *texInfo,
                                                   struct hal_tex_info *relocBase)
{
    int i;

    /* The first 8 dword-sized fields (+0x00..+0x1C) are relocatable
     * offsets; walk them as an int array from the tex_info origin. */
    for (i = 0; i < 8; ++i)
    {
        if (((int *)texInfo)[i])
            ((int *)texInfo)[i] += (int)relocBase;
    }
    if (texInfo->palette_offset)
        texInfo->palette_offset += (int)relocBase;
    if (texInfo->name)
        texInfo->name += (int)relocBase;
}

/* ------------------------------------------------------------------ */
/*  Loading of texture files                                          */
/* ------------------------------------------------------------------ */

/* A rest of up to this many bytes behind the last chunk is padding. */
#define HALHELPER_MAX_PADDING 16

/*
 * Counts the chunks of a file. Gives NULL when all of them are right, otherwise what is wrong; text is room for it.
 * Guard: the offsets, the size and the format of every texture.
 */
static const char *halHelper_CheckTexChunks(const uint8_t *data, uint32_t size, int *count, char *text, size_t textSize)
{
    uint32_t offset = 0;

    *count = 0;

    while (offset < size && size - offset > HALHELPER_MAX_PADDING)
    {
        const struct halHelper_tex_chunk *chunk = (const struct halHelper_tex_chunk *)(data + offset);
        uint32_t rest = size - offset;
        const char *error;

        if (rest < sizeof(*chunk) || chunk->chunkSize < sizeof(chunk->texInfo) ||
            chunk->chunkSize > rest - sizeof(chunk->chunkSize))
        {
            return "damaged texture";
        }

        ++*count;
        error = halHelper_CheckTexture(&chunk->texInfo, chunk->chunkSize, 0, sizeof(chunk->texInfo),
                                       HALHELPER_MAX_TEXTURE_NAME);

        if (error != NULL)
        {
            snprintf(text, textSize, "chunk %d: %s", *count, error);
            return text;
        }

        /* The last chunk may end without padding, so this can be up to 3 bytes past the end. */
        offset += HALHELPER_CHUNK_STEP(chunk->chunkSize);
    }

    return *count == 0 ? "damaged texture" : NULL;
}

void *halHelper_LoadTexChunks(const char *resourceName, int neededCount, int *chunkCount)
{
    void *data;
    int size;
    int count;
    enum gsys_load_file_result result;
    const char *error;
    char text[128];

    /* Port change: one call loads the file. The original asks for the length, allocates, loads, reads and unloads. */
    result = gsys_LoadFile(game_ThreadIndex_704FF0, game_DataResourceId_7051F0, resourceName, 0, &data, &size);

    if (result != GSYS_LOAD_FILE_OK)
    {
        data_EndForBadFile(resourceName, gsys_GetLoadFileResultText(result));
    }

    /* Guard: a chunk that is cut, or a texture the renderer cannot read. */
    error = halHelper_CheckTexChunks(data, (uint32_t)size, &count, text, sizeof(text));

    if (error != NULL)
    {
        data_EndForBadFile(resourceName, error);
    }

    /* Guard: the caller reads the textures by fixed numbers. */
    if (count < neededCount)
    {
        snprintf(text, sizeof(text), "has %d textures, needs %d", count, neededCount);
        data_EndForBadFile(resourceName, text);
    }

    if (chunkCount != NULL)
    {
        *chunkCount = count;
    }

    return data;
}

struct hal_tex_info *halHelper_GetTexInfo(void *chunks, int index)
{
    struct halHelper_tex_chunk *chunk = chunks;

    for (int i = 0; i < index; ++i)
    {
        chunk = (struct halHelper_tex_chunk *)((char *)chunk + HALHELPER_CHUNK_STEP(chunk->chunkSize));
    }

    return &chunk->texInfo;
}

/* ------------------------------------------------------------------ */
/*  0x46C343                                                          */
/* ------------------------------------------------------------------ */

int16_t __cdecl halHelper_LoadAsMaterial_46C343(const char *resourceName,
                                                char       *materialName,
                                                int16_t     texFlagsOR)
{
    int16_t              slotIndex;
    struct hal_material  material;
    struct halHelper_tex_chunk *data;
    struct hal_tex_info *texInfo;

    data = halHelper_LoadTexChunks(resourceName, 1, NULL);
    texInfo = &data->texInfo;
    halHelper_FixupTexInfoPointers_46C2D0(texInfo, texInfo);

    material.type = 1;
    material.ambient = 0.2f;
    material.diffuse = 1.0f;
    material.specular = 0;
    material.shininess = 1;

    texInfo->texture_format.formatWord |= texFlagsOR;

    if (materialName)
    {
        strncpy(material.name, materialName, 0x10u);
        texInfo->name = material.name;
    }
    else
    {
        strncpy(material.name, texInfo->name, 0x10u);
    }

    slotIndex = hal_CreateMaterial_5698B0(&material, texInfo, 0);
    gsys_free_584960(data);
    return slotIndex;
}

/* ------------------------------------------------------------------ */
/*  0x46C416                                                          */
/* ------------------------------------------------------------------ */

uint16_t *__cdecl halHelper_LoadMaterialList_46C416(const char *resourceName, const char *materialNamePrefix,
                                                    uint16_t *outMaterials, int16_t texFlagsOR, int groupSize,
                                                    int neededCount, int maxCount)
{
    uint16_t *materials;
    int i;
    struct halHelper_tex_chunk *chunk;
    struct hal_material material;
    struct halHelper_tex_chunk *data;
    int count;

    /* Port change: the caller tells how many textures it uses and has room for. The original takes what the file has. */
    data = halHelper_LoadTexChunks(resourceName, neededCount, &count);

    if (outMaterials)
    {
        /* Guard: the original writes past the end of the array. */
        if (count > maxCount)
        {
            gsys_log_588F60("halHelper_LoadMaterialList(): \"%s\" has %d textures, only the first %d are used\n",
                            resourceName, count, maxCount);
            count = maxCount;
        }

        materials = outMaterials;
    }
    else
    {
        materials = (uint16_t *)gsys_Malloc_5846F0((unsigned int)(2 * count + 2), 0);
    }

    if (!materials)
    {
        /* Guard: ends the program. The original goes on and writes through NULL. */
        gsys_ReportFatalAssert(MATERIALS_NEQ_NULL_5F8E44, HAL_HELPER_C_5F8E14, 108);
    }

    material.type = 1;
    material.ambient = 0.2f;
    material.diffuse = 1.0f;
    material.specular = 0;
    material.shininess = 1;

    chunk = data;

    for (i = 0; i < count; ++i)
    {
        struct hal_tex_info *texInfo = &chunk->texInfo;

        halHelper_FixupTexInfoPointers_46C2D0(texInfo, texInfo);

        if (groupSize && i % groupSize)
        {
            materials[i] = materials[i - i % groupSize];
        }
        else
        {
            texInfo->texture_format.formatWord |= texFlagsOR;

            if (materialNamePrefix)
            {
                sprintf(material.name, "%s%d", materialNamePrefix, i);
                texInfo->name = material.name;
            }
            else
            {
                strncpy(material.name, texInfo->name, 0x10u);
            }

            materials[i] = (uint16_t)hal_CreateMaterial_5698B0(&material, texInfo, 0);
        }

        chunk = (struct halHelper_tex_chunk *)((char *)chunk + HALHELPER_CHUNK_STEP(chunk->chunkSize));
    }

    if (!outMaterials)
    {
        materials[i] = (uint16_t)-1;
    }

    gsys_free_584960(data);
    return materials;
}

/* ------------------------------------------------------------------ */
/*  0x46C68D                                                          */
/* ------------------------------------------------------------------ */

void __cdecl halHelper_LoadStripAsMaterials_46C68D(const char *resourceName, const char *materialNamePrefix,
                                                   uint16_t sliceHeight, int16_t *outMaterials, int maxSlices,
                                                   int16_t texFlagsOR, int neededSlices)
{
    struct hal_material material;
    int sliceBytes;
    int i;
    int sliceCount;
    struct halHelper_tex_chunk *data;
    struct hal_tex_info *texInfo;

    data = halHelper_LoadTexChunks(resourceName, 1, NULL);
    texInfo = &data->texInfo;
    halHelper_FixupTexInfoPointers_46C2D0(texInfo, texInfo);

    /* Guard: the slices would all take the start of the map, whose scale has to fit their height, too. */
    if ((texInfo->texture_format.formatWord & (HMT_TEX_FORMAT_ALPHA_MAP4 | HMT_TEX_FORMAT_ALPHA_MAP8)) != 0)
    {
        data_EndForBadFile(resourceName, "a texture that is cut into slices cannot have an alpha map");
    }

    sliceCount = texInfo->height / sliceHeight;

    /* Guard: the original leaves the materials of the missing slices as they are. */
    if (sliceCount < neededSlices)
    {
        char text[96];

        snprintf(text, sizeof(text), "has %d slices of %d rows, needs %d", sliceCount, sliceHeight, neededSlices);
        data_EndForBadFile(resourceName, text);
    }

    if (sliceCount > maxSlices)
    {
        sliceCount = maxSlices;
    }

    texInfo->height = (int16_t)sliceHeight;

    switch (texInfo->texture_format.formatWord & 0xF)
    {
        case 0:
            sliceBytes = (texInfo->width + 1) >> 1;
            break;
        case 1:
            sliceBytes = texInfo->width;
            break;
        case 2:
            sliceBytes = 2 * texInfo->width;
            break;
        case 3:
            if ((texInfo->texture_format.formatWord & 0x8000) != 0)
            {
                sliceBytes = 4 * texInfo->width;
            }
            else
            {
                sliceBytes = 3 * texInfo->width;
            }

            break;
        case 4:
            if ((texInfo->texture_format.formatWord & 0x8000) != 0)
            {
                sliceBytes = texInfo->width;
            }
            else
            {
                sliceBytes = (texInfo->width + 1) >> 1;
            }

            break;
        case 5:
            sliceBytes = texInfo->width;
            break;
        default:
            sliceBytes = 0;
            break;
    }

    /* Bytes of a row until here. */
    sliceBytes *= sliceHeight;

    material.type = 1;
    material.ambient = 0.2f;
    material.diffuse = 1.0f;
    material.specular = 0;
    material.shininess = 1;

    texInfo->texture_format.formatWord |= texFlagsOR;

    /* Guard: the original writes every name over the one in the file, which may be shorter. */
    texInfo->name = material.name;

    for (i = 0; i < sliceCount; ++i)
    {
        sprintf(material.name, "%s_%d", materialNamePrefix, i);
        *outMaterials = hal_CreateMaterial_5698B0(&material, texInfo, 0);
        texInfo->data += sliceBytes;
        ++outMaterials;
    }

    gsys_free_584960(data);
}
