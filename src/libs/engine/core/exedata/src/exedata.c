/**
 * @file exedata.c
 * @brief Locating the data of the original game executable in a loaded copy of the file, and placeholder data.
 */

#include "exedata/exedata.h"

#include <string.h>

/* Virtual addresses of the items in Rogue Squadron.EXE v1.01.00. */
#define EXEDATA_VA_CREDITS 0x5EB3E0u   /* NUL-terminated markup script */
#define EXEDATA_VA_COPYRIGHT 0x5F2ED0u /* 2 x 10 pointers to NUL-terminated lines */

/* Longest text accepted, without its NUL. */
#define EXEDATA_MAX_TEXT 16384u

/* PRes sheet header: magic, big-endian width, height, RLE stream size, decoded size, palette; the RLE stream
 * follows at EXEDATA_PRES_HEADER_SIZE. */
#define EXEDATA_PRES_HEADER_SIZE 0x422u
#define EXEDATA_PRES_WIDTH 0x0Au
#define EXEDATA_PRES_HEIGHT 0x0Cu
#define EXEDATA_PRES_PACKED_SIZE 0x10u
#define EXEDATA_PRES_UNPACKED_SIZE 0x14u
#define EXEDATA_PRES_PALETTE 0x22u

/* Placeholder sheet layout. */
#define PLACEHOLDER_WIDTH 772u
#define PLACEHOLDER_HEIGHT 10u
#define PLACEHOLDER_FRAMES 128u
#define PLACEHOLDER_FRAME_WIDTH 5u
#define PLACEHOLDER_FRAME_HEIGHT 8u
#define PLACEHOLDER_FRAME_STEP 6u /* frame width + one background column */
#define PLACEHOLDER_SPACE_FRAME 32u

static const uint32_t exedata_SheetVas[EXEDATA_SHEET_COUNT] = {
    0x61A648u, 0x61EE50u, 0x6240A0u, 0x629B60u, 0x62DF68u,
};

static const uint32_t exedata_SheetSizes[EXEDATA_SHEET_COUNT] = {
    18435u, 21067u, 23227u, 12044u, 18435u,
};

static const char exedata_PlaceholderCredits[] = "#q";
static const char exedata_PlaceholderLine[] = "";

static uint32_t exedata_Read32(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint32_t exedata_Read16(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8);
}

static void exedata_WriteBe16(unsigned char *p, uint32_t value)
{
    p[0] = (unsigned char)(value >> 8);
    p[1] = (unsigned char)value;
}

static void exedata_WriteBe32(unsigned char *p, uint32_t value)
{
    exedata_WriteBe16(p, value >> 16);
    exedata_WriteBe16(p + 2, value);
}

uint32_t exedata_Crc32(const unsigned char *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    int bit;

    for (i = 0; i < size; i++)
    {
        crc ^= data[i];
        for (bit = 0; bit < 8; bit++)
        {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }

    return ~crc;
}

enum exedata_result exedata_CheckImage(const unsigned char *image, size_t size)
{
    if (image == NULL)
    {
        return EXEDATA_ERR_ARGUMENT;
    }

    if (size != EXEDATA_FILE_SIZE)
    {
        return EXEDATA_ERR_SIZE;
    }

    if (exedata_Crc32(image, size) != EXEDATA_FILE_CRC32)
    {
        return EXEDATA_ERR_CHECKSUM;
    }

    return EXEDATA_OK;
}

int exedata_VaToOffset(const unsigned char *image, size_t size, uint32_t va, uint32_t length, uint32_t *offset)
{
    uint32_t pe;
    uint32_t sections;
    uint32_t optionalSize;
    uint64_t table;
    uint32_t imageBase;
    uint32_t rva;
    uint32_t i;

    if (image == NULL || offset == NULL || size < 0x40u)
    {
        return 0;
    }

    pe = exedata_Read32(image + 0x3C);
    if ((uint64_t)pe + 24u > size || memcmp(image + pe, "PE\0\0", 4) != 0)
    {
        return 0;
    }

    sections = exedata_Read16(image + pe + 6);
    optionalSize = exedata_Read16(image + pe + 20);
    table = (uint64_t)pe + 24u + optionalSize;
    if (optionalSize < 32u || table + 40u * (uint64_t)sections > size)
    {
        return 0;
    }

    imageBase = exedata_Read32(image + pe + 24 + 28);
    if (va < imageBase)
    {
        return 0;
    }

    rva = va - imageBase;
    for (i = 0; i < sections; i++)
    {
        const unsigned char *section = image + table + 40u * (uint64_t)i;
        uint32_t virtualAddress = exedata_Read32(section + 12);
        uint32_t rawSize = exedata_Read32(section + 16);
        uint32_t rawOffset = exedata_Read32(section + 20);

        if (rva >= virtualAddress && rva - virtualAddress < rawSize && length <= rawSize - (rva - virtualAddress) &&
            (uint64_t)rawOffset + rawSize <= size)
        {
            *offset = rawOffset + (rva - virtualAddress);
            return 1;
        }
    }

    return 0;
}

/* Returns the NUL-terminated text at va inside the image, or NULL. */
static const char *exedata_Text(const unsigned char *image, size_t size, uint32_t va)
{
    uint32_t offset;
    size_t limit;

    if (!exedata_VaToOffset(image, size, va, 1, &offset))
    {
        return NULL;
    }

    limit = size - offset;
    if (limit > EXEDATA_MAX_TEXT + 1u)
    {
        limit = EXEDATA_MAX_TEXT + 1u;
    }

    if (memchr(image + offset, 0, limit) == NULL)
    {
        return NULL;
    }

    return (const char *)image + offset;
}

size_t exedata_SheetSize(enum exedata_sheet sheet)
{
    if ((unsigned)sheet >= (unsigned)EXEDATA_SHEET_COUNT)
    {
        return 0;
    }

    return exedata_SheetSizes[sheet];
}

static int exedata_TargetsValid(const struct exedata_targets *targets)
{
    int i;

    if (targets == NULL || targets->credits == NULL)
    {
        return 0;
    }

    for (i = 0; i < EXEDATA_SHEET_COUNT; i++)
    {
        if (targets->sheets[i] == NULL || targets->sheetSizes[i] != exedata_SheetSizes[i])
        {
            return 0;
        }
    }

    for (i = 0; i < EXEDATA_COPYRIGHT_BLOCKS; i++)
    {
        if (targets->copyright[i] == NULL)
        {
            return 0;
        }
    }

    return 1;
}

enum exedata_result exedata_Extract(const unsigned char *image, size_t size, const struct exedata_targets *targets)
{
    uint32_t sheetOffsets[EXEDATA_SHEET_COUNT];
    const char *lines[EXEDATA_COPYRIGHT_BLOCKS][EXEDATA_COPYRIGHT_LINES];
    const char *credits;
    uint32_t table;
    int block;
    int line;
    int i;

    if (image == NULL || !exedata_TargetsValid(targets))
    {
        return EXEDATA_ERR_ARGUMENT;
    }

    /* Locate and check everything before writing anything. */
    for (i = 0; i < EXEDATA_SHEET_COUNT; i++)
    {
        if (!exedata_VaToOffset(image, size, exedata_SheetVas[i], exedata_SheetSizes[i], &sheetOffsets[i]) ||
            memcmp(image + sheetOffsets[i], "PRes", 4) != 0)
        {
            return EXEDATA_ERR_LAYOUT;
        }
    }

    credits = exedata_Text(image, size, EXEDATA_VA_CREDITS);
    if (credits == NULL)
    {
        return EXEDATA_ERR_LAYOUT;
    }

    if (!exedata_VaToOffset(image, size, EXEDATA_VA_COPYRIGHT, EXEDATA_COPYRIGHT_BLOCKS * EXEDATA_COPYRIGHT_LINES * 4,
                            &table))
    {
        return EXEDATA_ERR_LAYOUT;
    }

    for (block = 0; block < EXEDATA_COPYRIGHT_BLOCKS; block++)
    {
        for (line = 0; line < EXEDATA_COPYRIGHT_LINES; line++)
        {
            uint32_t va = exedata_Read32(image + table + 4u * (uint32_t)(block * EXEDATA_COPYRIGHT_LINES + line));

            lines[block][line] = exedata_Text(image, size, va);
            if (lines[block][line] == NULL)
            {
                return EXEDATA_ERR_LAYOUT;
            }
        }
    }

    for (i = 0; i < EXEDATA_SHEET_COUNT; i++)
    {
        memcpy(targets->sheets[i], image + sheetOffsets[i], exedata_SheetSizes[i]);
    }

    *targets->credits = credits;
    for (block = 0; block < EXEDATA_COPYRIGHT_BLOCKS; block++)
    {
        for (line = 0; line < EXEDATA_COPYRIGHT_LINES; line++)
        {
            targets->copyright[block][line] = lines[block][line];
        }
    }

    return EXEDATA_OK;
}

/* Colour index of pixel p (row-major) of the placeholder sheet. */
static unsigned char exedata_PlaceholderPixel(uint32_t p)
{
    uint32_t x = p % PLACEHOLDER_WIDTH;
    uint32_t y = p / PLACEHOLDER_WIDTH;
    uint32_t frame;

    if (y < 1u || y > PLACEHOLDER_FRAME_HEIGHT || x < 1u)
    {
        return 0;
    }

    frame = (x - 1u) / PLACEHOLDER_FRAME_STEP;
    if (frame >= PLACEHOLDER_FRAMES || (x - 1u) % PLACEHOLDER_FRAME_STEP >= PLACEHOLDER_FRAME_WIDTH)
    {
        return 0;
    }

    return (unsigned char)(frame == PLACEHOLDER_SPACE_FRAME ? 1u : 0xFFu);
}

size_t exedata_BuildPlaceholderSheet(unsigned char *dst, size_t capacity)
{
    const uint32_t pixels = PLACEHOLDER_WIDTH * PLACEHOLDER_HEIGHT;
    size_t out = EXEDATA_PRES_HEADER_SIZE;
    uint32_t p = 0;

    if (dst == NULL || capacity < EXEDATA_PRES_HEADER_SIZE)
    {
        return 0;
    }

    /* RLE stream of fill runs: header byte ((count - 1) << 1) | 1, then the colour; count 1..128. */
    while (p < pixels)
    {
        unsigned char colour = exedata_PlaceholderPixel(p);
        uint32_t count = 1;

        while (count < 128u && p + count < pixels && exedata_PlaceholderPixel(p + count) == colour)
        {
            count++;
        }

        if (capacity - out < 2u)
        {
            return 0;
        }

        dst[out++] = (unsigned char)(((count - 1u) << 1) | 1u);
        dst[out++] = colour;
        p += count;
    }

    memset(dst, 0, EXEDATA_PRES_HEADER_SIZE);
    memcpy(dst, "PRes", 4);
    exedata_WriteBe16(dst + EXEDATA_PRES_WIDTH, PLACEHOLDER_WIDTH);
    exedata_WriteBe16(dst + EXEDATA_PRES_HEIGHT, PLACEHOLDER_HEIGHT);
    exedata_WriteBe32(dst + EXEDATA_PRES_PACKED_SIZE, (uint32_t)(out - EXEDATA_PRES_HEADER_SIZE));
    exedata_WriteBe32(dst + EXEDATA_PRES_UNPACKED_SIZE, pixels);
    memset(dst + EXEDATA_PRES_PALETTE + 4u * 255u, 0xFF, 4); /* palette entry 255: white, opaque */

    return out;
}

enum exedata_result exedata_LoadPlaceholders(const struct exedata_targets *targets)
{
    int block;
    int line;
    int i;

    if (!exedata_TargetsValid(targets))
    {
        return EXEDATA_ERR_ARGUMENT;
    }

    for (i = 0; i < EXEDATA_SHEET_COUNT; i++)
    {
        memset(targets->sheets[i], 0, targets->sheetSizes[i]);
        if (exedata_BuildPlaceholderSheet(targets->sheets[i], targets->sheetSizes[i]) == 0)
        {
            return EXEDATA_ERR_ARGUMENT;
        }
    }

    *targets->credits = exedata_PlaceholderCredits;
    for (block = 0; block < EXEDATA_COPYRIGHT_BLOCKS; block++)
    {
        for (line = 0; line < EXEDATA_COPYRIGHT_LINES; line++)
        {
            targets->copyright[block][line] = exedata_PlaceholderLine;
        }
    }

    return EXEDATA_OK;
}

const char *exedata_ResultText(enum exedata_result result)
{
    switch (result)
    {
        case EXEDATA_OK:
            return "ok";
        case EXEDATA_ERR_SIZE:
            return "unexpected file size";
        case EXEDATA_ERR_CHECKSUM:
            return "unexpected checksum";
        case EXEDATA_ERR_LAYOUT:
            return "data not found at the expected places";
        case EXEDATA_ERR_ARGUMENT:
            return "invalid argument";
        default:
            return "unknown result";
    }
}
