/**
 * @file halHelper_texture_check.c
 * @brief Check of a texture record before its offsets become pointers.
 *
 * Guard: the whole file.
 */

#include <stdbool.h>
#include <string.h>

#include "halHelper/texture_check.h"
#include "object/hmt.h"

/* The record; the offsets are those of struct hal_tex_info. */
#define TEXTURE_DATA 0x00
#define TEXTURE_ALPHA_MAP 0x04
#define TEXTURE_PALETTE 0x20
#define TEXTURE_NAME 0x24
#define TEXTURE_WIDTH 0x28
#define TEXTURE_HEIGHT 0x2A
#define TEXTURE_LEVELS 0x2C
#define TEXTURE_ALPHA_EXP 0x2D
#define TEXTURE_FORMAT 0x2E

struct halHelper_texture_range
{
    const uint8_t *image;
    size_t size;
    uint32_t dataStart;
};

static uint16_t halHelper_Read16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t halHelper_Read32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Whether a block of length bytes at offset lies between the tables and the end of the image. */
static bool halHelper_IsInData(const struct halHelper_texture_range *range, uint32_t offset, uint32_t length)
{
    return offset != 0 && offset >= range->dataStart && offset <= range->size && length <= range->size - offset;
}

static bool halHelper_IsNameInData(const struct halHelper_texture_range *range, uint32_t offset, size_t maxLength)
{
    size_t rest;

    if (!halHelper_IsInData(range, offset, 1))
    {
        return false;
    }

    rest = range->size - offset;
    return memchr(range->image + offset, 0, rest < maxLength + 1 ? rest : maxLength + 1) != NULL;
}

/* Bytes of one row of pixels of the given class. */
static uint32_t halHelper_GetRowBytes(unsigned int pixelClass, bool hasAlpha, uint32_t width)
{
    switch (pixelClass)
    {
        case HMT_TEX_CLASS_PAL16:
            return (width + 1) / 2;
        case HMT_TEX_CLASS_PAL256:
            return width;
        case HMT_TEX_CLASS_ARGB1555:
            return 2 * width;
        case HMT_TEX_CLASS_RGB:
            return (hasAlpha ? 4 : 3) * width;
        case HMT_TEX_CLASS_I4:
            return hasAlpha ? width : (width + 1) / 2;
        default: /* HMT_TEX_CLASS_I8 */
            return hasAlpha ? 2 * width : width;
    }
}

/* Checks the alpha map: one value covers scale x scale pixels, and 4-bit values are packed two to a byte. */
static const char *halHelper_CheckAlphaMap(const struct halHelper_texture_range *range, const uint8_t *record,
                                           uint32_t width, uint32_t height, bool packed)
{
    uint32_t scale = (uint32_t)1 << (record[TEXTURE_ALPHA_EXP] & 31);
    uint32_t rowBytes = (width + (scale - 1)) / scale;
    uint32_t rows = (height + (scale - 1)) / scale;

    if (packed)
    {
        rowBytes = (rowBytes + 1) / 2;
    }

    if (!halHelper_IsInData(range, halHelper_Read32(record + TEXTURE_ALPHA_MAP), rowBytes * rows))
    {
        return "texture alpha map outside the texture data";
    }

    /* The renderer enlarges the map in whole bytes and rows, into a buffer of the size of the texture. */
    if (width % scale != 0 || height % scale != 0 || (packed && width / scale % 2 != 0))
    {
        return "texture size does not fit the scale of its alpha map";
    }

    return NULL;
}

const char *halHelper_CheckTexture(const void *image, size_t size, size_t record, uint32_t dataStart,
                                   unsigned int maxNameLength)
{
    const struct halHelper_texture_range range = {image, size, dataStart};
    const uint8_t *texture = range.image + record;
    uint32_t width = halHelper_Read16(texture + TEXTURE_WIDTH);
    uint32_t height = halHelper_Read16(texture + TEXTURE_HEIGHT);
    unsigned int format = halHelper_Read16(texture + TEXTURE_FORMAT);
    unsigned int pixelClass = format & HMT_TEX_FORMAT_CLASS_MASK;
    bool hasAlpha = (format & HMT_TEX_FORMAT_ALPHA) != 0;
    bool hasMap4 = (format & HMT_TEX_FORMAT_ALPHA_MAP4) != 0;
    bool hasMap8 = (format & HMT_TEX_FORMAT_ALPHA_MAP8) != 0;

    if (!halHelper_IsNameInData(&range, halHelper_Read32(texture + TEXTURE_NAME), maxNameLength))
    {
        return "texture name outside the file or too long";
    }

    if (width == 0 || height == 0)
    {
        return "texture without pixels";
    }

    if (width > HALHELPER_MAX_TEXTURE_SIDE || height > HALHELPER_MAX_TEXTURE_SIDE)
    {
        return "texture with more than 1024 pixels on a side";
    }

    if (pixelClass > HMT_TEX_CLASS_I8)
    {
        return "unknown texture pixel class";
    }

    if ((format & HMT_TEX_FORMAT_SINGLE_LEVEL) == 0 && texture[TEXTURE_LEVELS] != 1)
    {
        return "texture with more than one level";
    }

    if (!halHelper_IsInData(&range, halHelper_Read32(texture + TEXTURE_DATA),
                            halHelper_GetRowBytes(pixelClass, hasAlpha, width) * height))
    {
        return "texture pixels outside the texture data";
    }

    if (pixelClass == HMT_TEX_CLASS_PAL16 || pixelClass == HMT_TEX_CLASS_PAL256)
    {
        uint32_t colors = pixelClass == HMT_TEX_CLASS_PAL16 ? 16 : 256;

        if (!halHelper_IsInData(&range, halHelper_Read32(texture + TEXTURE_PALETTE), colors * (hasAlpha ? 4 : 3)))
        {
            return "texture palette outside the texture data";
        }
    }

    /* The renderer reads these two pixels at a time, also at the end of a row. */
    if (width % 2 != 0 &&
        ((pixelClass == HMT_TEX_CLASS_I4 && hasMap8) || (pixelClass == HMT_TEX_CLASS_I8 && !hasAlpha)))
    {
        return "texture of this pixel class with an odd width";
    }

    if ((hasMap4 || hasMap8) &&
        (pixelClass == HMT_TEX_CLASS_ARGB1555 || pixelClass == HMT_TEX_CLASS_I4 || pixelClass == HMT_TEX_CLASS_I8))
    {
        return halHelper_CheckAlphaMap(&range, texture, width, height, hasMap4);
    }

    return NULL;
}
