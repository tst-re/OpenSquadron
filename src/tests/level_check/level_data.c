/**
 * @file level_data.c
 * @brief Builds the files of the level tests.
 */

#include <string.h>

#include "level_data.h"

uint8_t hmp[HMP_SIZE];
uint8_t level_tex[LEVEL_TEX_SIZE];
uint8_t level_text[LEVEL_TEXT_SIZE];

void put16(uint8_t *buf, uint32_t offset, uint32_t value)
{
    buf[offset] = (uint8_t)value;
    buf[offset + 1] = (uint8_t)(value >> 8);
}

void put32(uint8_t *buf, uint32_t offset, uint32_t value)
{
    put16(buf, offset, value & 0xFFFF);
    put16(buf, offset + 2, value >> 16);
}

static void put_float(uint8_t *buf, uint32_t offset, float value)
{
    memcpy(buf + offset, &value, sizeof(value));
}

void build_level(void)
{
    uint32_t i;

    memset(hmp, 0, sizeof(hmp));
    put_float(hmp, HMP_VSCALE, 0.05f);
    put16(hmp, HMP_CELL_COUNT, 3);
    put16(hmp, HMP_TEXTURE_COUNT, LEVEL_TEXTURES);
    put32(hmp, HMP_CELL_OFFSET, HMP_CELLS);
    put32(hmp, HMP_LIGHT_OFFSET, HMP_LIGHTS);
    put16(hmp, HMP_GRID_WIDTH, 4);
    put16(hmp, HMP_GRID_HEIGHT, 4);

    for (i = 0; i < 16; ++i)
    {
        put16(hmp, HMP_WORDS + 2 * i, i % 3);
    }

    put32(hmp, HMP_LIGHTS, 2);
    put_float(hmp, HMP_LIGHT0, 255.0f);
    put_float(hmp, HMP_LIGHT0 + 20, 1.0f);
    hmp[HMP_LIGHT1 + HMP_LIGHT_TYPE] = 1;
    put_float(hmp, HMP_LIGHT1 + 28, 2.0f);

    /* The first cell is flat, the others are rough. */
    for (i = 1; i < 3; ++i)
    {
        put16(hmp, HMP_CELLS + 30 * i, i - 1);
        hmp[HMP_CELLS + 30 * i + 5 + 12] = 100;
    }

    memset(level_tex, 0xFF, sizeof(level_tex));
    put16(level_tex, 0, 1);
    put16(level_tex, 4, 0);

    for (i = 0; i < LEVEL_TEXTURES; ++i)
    {
        memset(level_text + LEVEL_TEXTURE_SIZE * i, (int)i + 1, LEVEL_TEXTURE_SIZE);
    }
}
