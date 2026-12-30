/**
 * @file world_level_check.c
 * @brief Checks of the files of a level before the level loader uses them.
 *
 * Guard: the whole file.
 *
 * The offsets below are file offsets; the in-memory structs of world_internal.h have pointers in the same places.
 */

#include <string.h>

#include "internal/world_level_check.h"
#include "world/world.h"

#define HMP_ORIGIN_X 0x00
#define HMP_ORIGIN_Z 0x08
#define HMP_CELL_COUNT 0x18
#define HMP_TEXTURE_COUNT 0x1A
#define HMP_CELL_TABLE 0x1C
#define HMP_LIGHT_TABLE 0x20
#define HMP_GRID_WIDTH 0x24
#define HMP_GRID_HEIGHT 0x26
#define HMP_HEADER_SIZE 0x28

#define HMP_WORD_SIZE 2
#define HMP_CELL_SIZE 30
#define HMP_CELL_NO_TEXTURE 0xFFFF
#define HMP_LIGHT_HEADER_SIZE 12
#define HMP_LIGHT_SIZE 32
#define HMP_LIGHT_TYPE 0x0C
#define HMP_LIGHT_TYPE_DIRECTIONAL 0

#define HMP_MIN_GRID_SIDE 3
#define HMP_MAX_GRID_POSITIONS 65536

#define TEX_ENTRY_SIZE 4
#define TEX_NUMBER_MASK 0x3FFF
#define TEX_OTHER_ENTRY 0x8000
#define TEX_OTHER_ENTRY_MASK 0x7FFF

static uint16_t world_Read16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t world_Read32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Nonzero when the float at p is 0 or -0. */
static int world_IsZero(const uint8_t *p)
{
    return (world_Read32(p) & 0x7FFFFFFF) == 0;
}

/* Nonzero when [offset, offset + length) lies between start and the end of an image of size bytes. */
static int world_Fits(size_t size, uint64_t start, uint64_t offset, uint64_t length)
{
    return offset >= start && offset <= size && length <= size - offset;
}

const char *world_CheckHeightMap(const void *image, size_t size)
{
    const uint8_t *data = image;
    uint32_t gridWidth;
    uint32_t gridHeight;
    uint32_t cellCount;
    uint32_t cellIndex;
    uint32_t textureCount;
    uint32_t cellTable;
    uint32_t lightTable;
    uint32_t lightCount;
    uint32_t textureSlot;
    uint32_t i;
    uint64_t wordsEnd;
    uint64_t cellsEnd;
    uint64_t lightsEnd;

    if (size < HMP_HEADER_SIZE)
    {
        return "map shorter than its header";
    }

    if (!world_IsZero(data + HMP_ORIGIN_X) || !world_IsZero(data + HMP_ORIGIN_Z))
    {
        return "map does not start at (0, 0)";
    }

    gridWidth = world_Read16(data + HMP_GRID_WIDTH);
    gridHeight = world_Read16(data + HMP_GRID_HEIGHT);

    if (gridWidth < HMP_MIN_GRID_SIDE || gridHeight < HMP_MIN_GRID_SIDE)
    {
        return "grid too small";
    }

    if ((uint64_t)gridWidth * gridHeight > HMP_MAX_GRID_POSITIONS)
    {
        return "grid too large";
    }

    if (!world_Fits(size, HMP_HEADER_SIZE, HMP_HEADER_SIZE, (uint64_t)HMP_WORD_SIZE * gridWidth * gridHeight))
    {
        return "grid outside the file";
    }

    wordsEnd = HMP_HEADER_SIZE + (uint64_t)HMP_WORD_SIZE * gridWidth * gridHeight;
    lightTable = world_Read32(data + HMP_LIGHT_TABLE);

    if (!world_Fits(size, wordsEnd, lightTable, HMP_LIGHT_HEADER_SIZE))
    {
        return "light table outside the file or inside the grid";
    }

    lightCount = world_Read32(data + lightTable);
    lightsEnd = lightTable + HMP_LIGHT_HEADER_SIZE + (uint64_t)HMP_LIGHT_SIZE * lightCount;

    if (lightsEnd > size)
    {
        return "lights outside the file";
    }

    cellCount = world_Read16(data + HMP_CELL_COUNT);
    cellTable = world_Read32(data + HMP_CELL_TABLE);
    cellsEnd = cellTable + (uint64_t)HMP_CELL_SIZE * cellCount;

    if (!world_Fits(size, wordsEnd, cellTable, (uint64_t)HMP_CELL_SIZE * cellCount))
    {
        return "cells outside the file or inside the grid";
    }

    if (cellTable < lightsEnd && lightTable < cellsEnd)
    {
        return "cells and lights overlap";
    }

    for (i = 0; i < gridWidth * gridHeight; ++i)
    {
        cellIndex = world_Read16(data + HMP_HEADER_SIZE + HMP_WORD_SIZE * i) & WORLD_HMAPWORD_CELL_INDEX_MASK;

        if (cellIndex >= cellCount)
        {
            return "grid names a cell that does not exist";
        }
    }

    textureCount = world_Read16(data + HMP_TEXTURE_COUNT);

    for (i = 0; i < cellCount; ++i)
    {
        textureSlot = world_Read16(data + cellTable + HMP_CELL_SIZE * i);

        if (textureSlot != HMP_CELL_NO_TEXTURE && textureSlot >= textureCount)
        {
            return "cell names a texture that does not exist";
        }
    }

    for (i = 0; i < lightCount; ++i)
    {
        if (data[lightTable + HMP_LIGHT_HEADER_SIZE + HMP_LIGHT_SIZE * i + HMP_LIGHT_TYPE] ==
            HMP_LIGHT_TYPE_DIRECTIONAL)
        {
            return NULL;
        }
    }

    return "no directional light";
}

const char *world_CheckTextureTable(const void *image, size_t size, unsigned int textureCount)
{
    const uint8_t *data = image;
    unsigned int textureId;
    unsigned int i;

    if ((uint64_t)TEX_ENTRY_SIZE * textureCount > size)
    {
        return "fewer textures than the map asks for";
    }

    for (i = 0; i < textureCount; ++i)
    {
        textureId = world_Read16(data + TEX_ENTRY_SIZE * i);

        if ((textureId & TEX_NUMBER_MASK) >= WORLD_LEVEL_MAX_TEXTURES)
        {
            return "texture number too large";
        }

        if ((textureId & TEX_OTHER_ENTRY) != 0 && (textureId & TEX_OTHER_ENTRY_MASK) >= textureCount)
        {
            return "texture stands for one that does not exist";
        }
    }

    return NULL;
}

const char *world_CheckTextures(const void *table, unsigned int textureCount, size_t size)
{
    const uint8_t *data = table;
    unsigned int number;
    unsigned int i;

    for (i = 0; i < textureCount; ++i)
    {
        number = world_Read16(data + TEX_ENTRY_SIZE * i) & TEX_NUMBER_MASK;

        if (number >= size / WORLD_LEVEL_TEXTURE_SIZE)
        {
            return "fewer textures than the texture table names";
        }
    }

    return NULL;
}
