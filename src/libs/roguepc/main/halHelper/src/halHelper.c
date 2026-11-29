/**
 * @file halHelper.c
 * @brief Texture-resource -> HAL material loaders.
 *
 * Faithful ports of the four hal_helper.c helpers at 0x46C2D0,
 * 0x46C343, 0x46C416 and 0x46C68D. Each resource chunk is laid out as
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
#include "internal/halHelper_internal.h"

#include "data/data.h"
#include "game/game.h"
#include "gsys/log.h"      /* gsys_ReportFatalAssert */
#include "gsys/memory.h"
#include "gsys/resource.h"
#include "hal/material.h"
#include "hal/types.h"

/* Original _assert(msg, file, line); it can return, so execution continues. */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

static const char HAL_HELPER_C_5F8D94[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\hal_helper.c";
static const char HAL_HELPER_C_5F8DD4[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\hal_helper.c";
static const char HAL_HELPER_C_5F8E14[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\hal_helper.c";
static const char HAL_HELPER_C_5F8E60[] = "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\hal_helper.c";
static const char DATA_NEQ_NULL_5F8DC4[] = "data != NULL";
static const char DATA_NEQ_NULL_5F8E04[] = "data != NULL";
static const char DATA_NEQ_NULL_5F8E90[] = "data != NULL";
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

    data = data_LoadRawDataDefault_469116(resourceName);
    if (!data)
        _assert(DATA_NEQ_NULL_5F8DC4, HAL_HELPER_C_5F8D94, 51);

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

uint16_t *__cdecl halHelper_LoadMaterialList_46C416(const char *resourceName,
                                                    const char *materialNamePrefix,
                                                    uint16_t   *outMaterials,
                                                    int16_t     texFlagsOR,
                                                    int         groupSize)
{
    uint16_t            *materials;
    int                  handleIndex;
    int                  size;
    unsigned int         payloadSize;
    int                  i;
    unsigned int         walkOffset;
    int                  chunkOffset;
    struct halHelper_tex_chunk *chunkPtr;
    struct halHelper_tex_chunk *chunk;
    struct hal_material  material;
    struct halHelper_tex_chunk *data;
    int                  count;

    size = gsys_GetResourceLength_5873F0(game_DataResourceId_7051F0, resourceName);
    data = gsys_Malloc_5846F0((unsigned int)size, 4);
    if (!data)
        data = gsys_Malloc_5846F0((unsigned int)size, 0);
    if (!data)
        _assert(DATA_NEQ_NULL_5F8E04, HAL_HELPER_C_5F8DD4, 94);

    payloadSize = (unsigned int)gsys_GetResourceLength_587480(game_DataResourceId_7051F0, resourceName);
    handleIndex = gsys_LoadResource_586E60(game_ThreadIndex_704FF0, NULL,
                                           game_DataResourceId_7051F0, resourceName, 0);
    gsys_GetData_587500(game_ThreadIndex_704FF0, NULL, (unsigned int)handleIndex,
                        0, (int)payloadSize, data);
    gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, handleIndex);

    chunkPtr = data;
    walkOffset = 0;
    count = 0;
    while (walkOffset < payloadSize - 16)
    {
        walkOffset += (chunkPtr->chunkSize + 7) & 0xFFFFFFFC;
        chunkPtr = (struct halHelper_tex_chunk *)((char *)data + walkOffset);
        ++count;
    }

    if (outMaterials)
        materials = outMaterials;
    else
        materials = (uint16_t *)gsys_Malloc_5846F0((unsigned int)(2 * count + 2), 0);
    if (!materials)
        _assert(MATERIALS_NEQ_NULL_5F8E44, HAL_HELPER_C_5F8E14, 108);

    material.type = 1;
    material.ambient = 0.2f;
    material.diffuse = 1.0f;
    material.specular = 0;
    material.shininess = 1;

    chunk = data;
    i = 0;
    chunkOffset = 0;
    while (i < count)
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
        chunkOffset += (chunk->chunkSize + 7) & 0xFFFFFFFC;
        chunk = (struct halHelper_tex_chunk *)((char *)data + chunkOffset);
        ++i;
    }

    if (!outMaterials)
        materials[i] = (uint16_t)-1;
    gsys_free_584960(data);
    return materials;
}

/* ------------------------------------------------------------------ */
/*  0x46C68D                                                          */
/* ------------------------------------------------------------------ */

void __cdecl halHelper_LoadStripAsMaterials_46C68D(const char *resourceName,
                                                   const char *materialNamePrefix,
                                                   uint16_t    sliceHeight,
                                                   int16_t    *outMaterials,
                                                   int         maxSlices,
                                                   int16_t     texFlagsOR)
{
    int                  bytesPerRow;
    struct hal_material  material;
    unsigned int         handleIndex;
    unsigned int         size;
    int                  sliceBytes;
    int                  i;
    int                  sliceCount;
    struct halHelper_tex_chunk *data;
    struct hal_tex_info *texInfo;

    size = (unsigned int)gsys_GetResourceLength_5873F0(game_DataResourceId_7051F0, resourceName);
    data = gsys_Malloc_5846F0(size, 0);
    if (!data)
        _assert(DATA_NEQ_NULL_5F8E90, HAL_HELPER_C_5F8E60, 163);

    handleIndex = (unsigned int)gsys_LoadResource_586E60(game_ThreadIndex_704FF0, NULL,
                                                         game_DataResourceId_7051F0, resourceName, 0);
    gsys_GetData_587500(game_ThreadIndex_704FF0, NULL, handleIndex, 0, (int)size, data);
    gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, (int)handleIndex);

    texInfo = &data->texInfo;
    halHelper_FixupTexInfoPointers_46C2D0(texInfo, texInfo);

    sliceCount = texInfo->height / sliceHeight;
    if (sliceCount > maxSlices)
        sliceCount = maxSlices;
    texInfo->height = (int16_t)sliceHeight;

    switch (texInfo->texture_format.formatWord & 0xF)
    {
        case 0:
            bytesPerRow = (texInfo->width + 1) >> 1;
            break;
        case 1:
            bytesPerRow = texInfo->width;
            break;
        case 2:
            bytesPerRow = 2 * texInfo->width;
            break;
        case 3:
            if ((texInfo->texture_format.formatWord & 0x8000) != 0)
                bytesPerRow = 4 * texInfo->width;
            else
                bytesPerRow = 3 * texInfo->width;
            break;
        case 4:
            if ((texInfo->texture_format.formatWord & 0x8000) != 0)
                bytesPerRow = texInfo->width;
            else
                bytesPerRow = (texInfo->width + 1) >> 1;
            break;
        case 5:
            bytesPerRow = texInfo->width;
            break;
        default:
            bytesPerRow = 0;
            break;
    }
    sliceBytes = bytesPerRow * sliceHeight;

    material.type = 1;
    material.ambient = 0.2f;
    material.diffuse = 1.0f;
    material.specular = 0;
    material.shininess = 1;

    texInfo->texture_format.formatWord |= texFlagsOR;

    for (i = 0; i < sliceCount; ++i)
    {
        sprintf(material.name, "%s_%d", materialNamePrefix, i);
        strcpy(texInfo->name, material.name);
        *outMaterials = hal_CreateMaterial_5698B0(&material, texInfo, 0);
        texInfo->data += sliceBytes;
        ++outMaterials;
    }

    gsys_free_584960(data);
}
