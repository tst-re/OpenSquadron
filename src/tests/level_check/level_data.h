#pragma once

/**
 * @file level_data.h
 * @brief A synthetic level for the tests of the level check and of the level loader: map, texture table and textures.
 *
 * The files are built in memory; a test damages one field with put16 or put32.
 */

#include <stddef.h>
#include <stdint.h>

/* A grid of 4 x 4 words, a directional and a point light, 3 cells, and 2 bytes behind the last cell. */
enum
{
    HMP_ORIGIN_X = 0x00,
    HMP_ORIGIN_Z = 0x08,
    HMP_VSCALE = 0x10,
    HMP_CELL_COUNT = 0x18,
    HMP_TEXTURE_COUNT = 0x1A,
    HMP_CELL_OFFSET = 0x1C,
    HMP_LIGHT_OFFSET = 0x20,
    HMP_GRID_WIDTH = 0x24,
    HMP_GRID_HEIGHT = 0x26,
    HMP_WORDS = 0x28,
    HMP_LIGHTS = HMP_WORDS + 2 * 4 * 4,
    HMP_LIGHT0 = HMP_LIGHTS + 12,
    HMP_LIGHT1 = HMP_LIGHT0 + 32,
    HMP_CELLS = HMP_LIGHT1 + 32,
    HMP_CELLS_END = HMP_CELLS + 3 * 30,
    HMP_SIZE = HMP_CELLS_END + 2
};

/** Type of a light, relative to its record. */
#define HMP_LIGHT_TYPE 12

/** Number of textures of the level; its texture table has an end marker behind them. */
#define LEVEL_TEXTURES 2

/** Size of the texture table. */
#define LEVEL_TEX_SIZE (4 * LEVEL_TEXTURES + 4)

/** Size of one texture. */
#define LEVEL_TEXTURE_SIZE 2096

/** Size of the file of textures. */
#define LEVEL_TEXT_SIZE (LEVEL_TEXTURES * LEVEL_TEXTURE_SIZE)

/** The map that build_level() makes. */
extern uint8_t hmp[HMP_SIZE];

/** The texture table that build_level() makes: the textures 1 and 0. */
extern uint8_t level_tex[LEVEL_TEX_SIZE];

/** The textures that build_level() makes. The bytes of a texture are its number + 1. */
extern uint8_t level_text[LEVEL_TEXT_SIZE];

/** Writes a little-endian 16-bit value. */
void put16(uint8_t *buf, uint32_t offset, uint32_t value);

/** Writes a little-endian 32-bit value. */
void put32(uint8_t *buf, uint32_t offset, uint32_t value);

/** Builds the three files of a valid level. */
void build_level(void);
