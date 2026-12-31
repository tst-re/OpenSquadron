/**
 * @file data_picture.c
 * @brief Loads the pictures with a header of their own: logo, titles, pilots' heads and the fillings of the big texts.
 *
 * Guard: the whole file.
 */

#include <stdint.h>
#include <stdio.h>

#include "data/data.h"
#include "game/game.h"
#include "gsys/resource.h"
#include "object/hmt.h"

/* The header: format, 2 bytes, width, height, 4 bytes. */
#define PICTURE_HEADER_SIZE 12
#define PICTURE_WIDTH 4
#define PICTURE_HEIGHT 6

#define PICTURE_MAX_SIDE 1024

static int data_Read16(const uint8_t *p)
{
    return p[0] | (p[1] << 8);
}

/* Bits of a pixel in the file, 0 for a format the callers cannot read: they have fixed rules for each class. */
static int data_GetPixelBits(int format)
{
    int hasAlpha = (format & HMT_TEX_FORMAT_ALPHA) != 0;

    if ((format & (HMT_TEX_FORMAT_ALPHA_MAP4 | HMT_TEX_FORMAT_ALPHA_MAP8)) != 0)
    {
        return 0;
    }

    switch (format & HMT_TEX_FORMAT_CLASS_MASK)
    {
        case HMT_TEX_CLASS_PAL16:
            return 4;
        case HMT_TEX_CLASS_PAL256:
            return 8;
        case HMT_TEX_CLASS_ARGB1555:
            return 16;
        case HMT_TEX_CLASS_RGB:
            return hasAlpha ? 32 : 0;
        case HMT_TEX_CLASS_I4:
            return hasAlpha ? 8 : 0;
        case HMT_TEX_CLASS_I8:
            return hasAlpha ? 0 : 8;
        default:
            return 0;
    }
}

static int data_GetPaletteSize(int format)
{
    int entrySize = (format & HMT_TEX_FORMAT_ALPHA) != 0 ? 4 : 3;

    switch (format & HMT_TEX_FORMAT_CLASS_MASK)
    {
        case HMT_TEX_CLASS_PAL16:
            return 16 * entrySize;
        case HMT_TEX_CLASS_PAL256:
            return 256 * entrySize;
        default:
            return 0;
    }
}

void *data_LoadPicture(const char *resourceName, int format, int tileWidth, int tileHeight)
{
    const uint8_t *header;
    void *data;
    int size;
    int width;
    int height;
    int pixelBits;
    int neededSize;
    char reason[128];
    enum gsys_load_file_result result;

    result = gsys_LoadFile(game_ThreadIndex_704FF0, game_DataResourceId_7051F0, resourceName, 0, &data, &size);

    if (result != GSYS_LOAD_FILE_OK)
    {
        data_EndForBadFile(resourceName, gsys_GetLoadFileResultText(result));
    }

    if (size < PICTURE_HEADER_SIZE)
    {
        data_EndForBadFile(resourceName, "too short for a picture");
    }

    header = data;
    width = data_Read16(header + PICTURE_WIDTH);
    height = data_Read16(header + PICTURE_HEIGHT);

    if (format == DATA_PICTURE_FORMAT_OF_FILE)
    {
        format = data_Read16(header);
    }

    if (width == 0 || height == 0)
    {
        data_EndForBadFile(resourceName, "picture without pixels");
    }

    if (width > PICTURE_MAX_SIDE || height > PICTURE_MAX_SIDE)
    {
        data_EndForBadFile(resourceName, "picture with more than 1024 pixels on a side");
    }

    if (width % tileWidth != 0 || height % tileHeight != 0)
    {
        snprintf(reason, sizeof(reason), "%d x %d pixels do not divide into whole tiles of %d x %d", width, height,
                 tileWidth, tileHeight);
        data_EndForBadFile(resourceName, reason);
    }

    pixelBits = data_GetPixelBits(format);

    if (pixelBits == 0)
    {
        snprintf(reason, sizeof(reason), "pictures cannot have the format 0x%04X", (unsigned int)format);
        data_EndForBadFile(resourceName, reason);
    }

    neededSize = PICTURE_HEADER_SIZE + data_GetPaletteSize(format) + (width * pixelBits + 7) / 8 * height;

    if (size < neededSize)
    {
        snprintf(reason, sizeof(reason), "has %d bytes, a picture of %d x %d pixels needs %d", size, width, height,
                 neededSize);
        data_EndForBadFile(resourceName, reason);
    }

    return data;
}
