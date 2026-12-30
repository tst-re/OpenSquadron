/**
 * @file test_level_check.c
 * @brief Unit tests of the checks of the level files: a synthetic level passes, and everything the level loader would
 *        follow out of a file, or a limit of the game would not hold, is rejected.
 *
 * The files are built in memory by build_level() (level_data.h); each test damages one field and checks the reason the
 * check returns.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include "internal/world_level_check.h"
#include "level_data.h"

/* The file and space for a grid of 65536 positions. */
static uint8_t g_large[HMP_SIZE + 2 * 65536];

static void assert_rejected(const char *error, const char *reason)
{
    assert_non_null(error);
    assert_string_equal(error, reason);
}

static void assert_map_rejected(size_t size, const char *reason)
{
    assert_rejected(world_CheckHeightMap(hmp, size), reason);
}

static int setup(void **state)
{
    (void)state;
    build_level();
    return 0;
}

/* The map */

static void test_level_check_valid_level_accepted(void **state)
{
    (void)state;
    assert_null(world_CheckHeightMap(hmp, HMP_SIZE));
    assert_null(world_CheckHeightMap(hmp, HMP_CELLS_END));
    assert_null(world_CheckTextureTable(level_tex, LEVEL_TEX_SIZE, LEVEL_TEXTURES));
    assert_null(world_CheckTextures(level_tex, LEVEL_TEXTURES, LEVEL_TEXT_SIZE));
}

/* A map that is cut anywhere is rejected. The copy ends where the file ends, so that AddressSanitizer sees a read. */
static void test_level_check_cut_map_rejected(void **state)
{
    (void)state;

    for (size_t size = 0; size < HMP_CELLS_END; ++size)
    {
        uint8_t *copy = malloc(size + 1);

        assert_non_null(copy);
        memcpy(copy + 1, hmp, size);
        assert_non_null(world_CheckHeightMap(copy + 1, size));
        free(copy);
    }

    assert_map_rejected(HMP_WORDS - 1, "map shorter than its header");
    assert_map_rejected(HMP_LIGHTS - 1, "grid outside the file");
    assert_map_rejected(HMP_CELLS_END - 1, "cells outside the file or inside the grid");
}

static void test_level_check_origin_rejected(void **state)
{
    (void)state;
    put32(hmp, HMP_ORIGIN_X, 0x3F800000);
    assert_map_rejected(HMP_SIZE, "map does not start at (0, 0)");
    put32(hmp, HMP_ORIGIN_X, 0x80000000u);
    assert_null(world_CheckHeightMap(hmp, HMP_SIZE));
    put32(hmp, HMP_ORIGIN_Z, 0x7FC00000);
    assert_map_rejected(HMP_SIZE, "map does not start at (0, 0)");
}

static void test_level_check_small_grid_rejected(void **state)
{
    (void)state;
    put16(hmp, HMP_GRID_WIDTH, 3);
    put16(hmp, HMP_GRID_HEIGHT, 3);
    assert_null(world_CheckHeightMap(hmp, HMP_SIZE));
    put16(hmp, HMP_GRID_WIDTH, 2);
    assert_map_rejected(HMP_SIZE, "grid too small");
    put16(hmp, HMP_GRID_WIDTH, 4);
    put16(hmp, HMP_GRID_HEIGHT, 0);
    assert_map_rejected(HMP_SIZE, "grid too small");
}

/* A grid of 256 x 256 positions is the largest; the tables follow it. */
static void test_level_check_large_grid(void **state)
{
    const uint32_t moved = 2 * 65536 - (HMP_LIGHTS - HMP_WORDS);

    (void)state;
    memset(g_large, 0, sizeof(g_large));
    memcpy(g_large, hmp, HMP_WORDS);
    memcpy(g_large + HMP_LIGHTS + moved, hmp + HMP_LIGHTS, HMP_SIZE - HMP_LIGHTS);
    put32(g_large, HMP_LIGHT_OFFSET, HMP_LIGHTS + moved);
    put32(g_large, HMP_CELL_OFFSET, HMP_CELLS + moved);
    put16(g_large, HMP_GRID_WIDTH, 256);
    put16(g_large, HMP_GRID_HEIGHT, 256);
    assert_null(world_CheckHeightMap(g_large, HMP_SIZE + moved));
    put16(g_large, HMP_GRID_HEIGHT, 257);
    assert_rejected(world_CheckHeightMap(g_large, HMP_SIZE + moved), "grid too large");

    /* The product does not fit into 32 bits. */
    put16(g_large, HMP_GRID_WIDTH, 0xFFFF);
    put16(g_large, HMP_GRID_HEIGHT, 0xFFFF);
    assert_rejected(world_CheckHeightMap(g_large, HMP_SIZE + moved), "grid too large");
}

static void test_level_check_grid_past_the_end_rejected(void **state)
{
    (void)state;
    put16(hmp, HMP_GRID_WIDTH, 200);
    put16(hmp, HMP_GRID_HEIGHT, 200);
    assert_map_rejected(HMP_SIZE, "grid outside the file");
}

static void test_level_check_light_table_offset_rejected(void **state)
{
    static const uint32_t offsets[] = {0, HMP_WORDS, HMP_LIGHTS - 1, HMP_SIZE - 11, HMP_SIZE, 0x80000000u, 0xFFFFFFF8u};

    (void)state;

    for (size_t i = 0; i < sizeof(offsets) / sizeof(offsets[0]); ++i)
    {
        put32(hmp, HMP_LIGHT_OFFSET, offsets[i]);
        assert_map_rejected(HMP_SIZE, "light table outside the file or inside the grid");
    }
}

static void test_level_check_light_count_rejected(void **state)
{
    /* The last three wrap to a small table when multiplied in 32 bits. */
    static const uint32_t counts[] = {6, 0x7FFFFFFF, 0xFFFFFFFFu, 0x08000000, 0x08000001, 0x80000000u};

    (void)state;

    for (size_t i = 0; i < sizeof(counts) / sizeof(counts[0]); ++i)
    {
        put32(hmp, HMP_LIGHTS, counts[i]);
        assert_map_rejected(HMP_SIZE, "lights outside the file");
    }
}

static void test_level_check_cell_table_rejected(void **state)
{
    static const uint32_t offsets[] = {0, HMP_LIGHTS - 1, HMP_CELLS + 3, HMP_SIZE + 1, 0x80000000u, 0xFFFFFFFFu};

    (void)state;

    for (size_t i = 0; i < sizeof(offsets) / sizeof(offsets[0]); ++i)
    {
        put32(hmp, HMP_CELL_OFFSET, offsets[i]);
        assert_map_rejected(HMP_SIZE, "cells outside the file or inside the grid");
    }

    put32(hmp, HMP_CELL_OFFSET, HMP_CELLS);
    put16(hmp, HMP_CELL_COUNT, 0xFFFF);
    assert_map_rejected(HMP_SIZE, "cells outside the file or inside the grid");
}

static void test_level_check_overlap_rejected(void **state)
{
    (void)state;
    put32(hmp, HMP_CELL_OFFSET, HMP_CELLS - 1);
    assert_map_rejected(HMP_SIZE, "cells and lights overlap");
    put32(hmp, HMP_CELL_OFFSET, HMP_LIGHTS);
    assert_map_rejected(HMP_SIZE, "cells and lights overlap");
}

/* The cells may also come before the lights. */
static void test_level_check_cells_before_lights_accepted(void **state)
{
    uint8_t lights[HMP_CELLS - HMP_LIGHTS];

    (void)state;
    memcpy(lights, hmp + HMP_LIGHTS, sizeof(lights));
    memmove(hmp + HMP_LIGHTS, hmp + HMP_CELLS, 3 * 30);
    memcpy(hmp + HMP_LIGHTS + 3 * 30, lights, sizeof(lights));
    put32(hmp, HMP_CELL_OFFSET, HMP_LIGHTS);
    put32(hmp, HMP_LIGHT_OFFSET, HMP_LIGHTS + 3 * 30);
    assert_null(world_CheckHeightMap(hmp, HMP_SIZE));
    put32(hmp, HMP_LIGHT_OFFSET, HMP_LIGHTS + 3 * 30 - 1);
    assert_non_null(world_CheckHeightMap(hmp, HMP_SIZE));
}

static void test_level_check_word_past_the_cells_rejected(void **state)
{
    (void)state;

    /* The upper three bits are flags. */
    put16(hmp, HMP_WORDS, 0xE002);
    assert_null(world_CheckHeightMap(hmp, HMP_SIZE));
    put16(hmp, HMP_WORDS + 2 * 15, 3);
    assert_map_rejected(HMP_SIZE, "grid names a cell that does not exist");
    build_level();
    put16(hmp, HMP_CELL_COUNT, 0);
    assert_map_rejected(HMP_SIZE, "grid names a cell that does not exist");
}

static void test_level_check_cell_past_the_textures_rejected(void **state)
{
    (void)state;
    put16(hmp, HMP_CELLS + 2 * 30, 0xFFFF);
    assert_null(world_CheckHeightMap(hmp, HMP_SIZE));
    put16(hmp, HMP_CELLS + 2 * 30, LEVEL_TEXTURES);
    assert_map_rejected(HMP_SIZE, "cell names a texture that does not exist");
}

static void test_level_check_no_directional_light_rejected(void **state)
{
    (void)state;
    hmp[HMP_LIGHT0 + HMP_LIGHT_TYPE] = 1;
    assert_map_rejected(HMP_SIZE, "no directional light");
    hmp[HMP_LIGHT1 + HMP_LIGHT_TYPE] = 0;
    assert_null(world_CheckHeightMap(hmp, HMP_SIZE));
    put32(hmp, HMP_LIGHTS, 0);
    assert_map_rejected(HMP_SIZE, "no directional light");
}

/* The texture table */

static void test_level_check_short_texture_table_rejected(void **state)
{
    static const char reason[] = "fewer textures than the map asks for";

    (void)state;
    assert_null(world_CheckTextureTable(level_tex, 4 * LEVEL_TEXTURES, LEVEL_TEXTURES));
    assert_rejected(world_CheckTextureTable(level_tex, 4 * LEVEL_TEXTURES - 1, LEVEL_TEXTURES), reason);
    assert_rejected(world_CheckTextureTable(level_tex, LEVEL_TEX_SIZE, 0xFFFF), reason);
}

static void test_level_check_texture_number_rejected(void **state)
{
    (void)state;
    put16(level_tex, 4, 299);
    assert_null(world_CheckTextureTable(level_tex, LEVEL_TEX_SIZE, LEVEL_TEXTURES));
    put16(level_tex, 4, 300);
    assert_rejected(world_CheckTextureTable(level_tex, LEVEL_TEX_SIZE, LEVEL_TEXTURES), "texture number too large");
    put16(level_tex, 4, 0x3FFF);
    assert_rejected(world_CheckTextureTable(level_tex, LEVEL_TEX_SIZE, LEVEL_TEXTURES), "texture number too large");
}

static void test_level_check_other_entry_rejected(void **state)
{
    static const char reason[] = "texture stands for one that does not exist";

    (void)state;
    put16(level_tex, 4, 0x8001);
    assert_null(world_CheckTextureTable(level_tex, LEVEL_TEX_SIZE, LEVEL_TEXTURES));
    put16(level_tex, 4, 0x8002);
    assert_rejected(world_CheckTextureTable(level_tex, LEVEL_TEX_SIZE, LEVEL_TEXTURES), reason);
    put16(level_tex, 4, 0xC001);
    assert_rejected(world_CheckTextureTable(level_tex, LEVEL_TEX_SIZE, LEVEL_TEXTURES), reason);
}

/* The textures */

static void test_level_check_missing_texture_rejected(void **state)
{
    static const char reason[] = "fewer textures than the texture table names";

    (void)state;
    assert_rejected(world_CheckTextures(level_tex, LEVEL_TEXTURES, LEVEL_TEXT_SIZE - 1), reason);
    put16(level_tex, 0, 0x4001);
    assert_null(world_CheckTextures(level_tex, LEVEL_TEXTURES, LEVEL_TEXT_SIZE));
    put16(level_tex, 0, LEVEL_TEXTURES);
    assert_rejected(world_CheckTextures(level_tex, LEVEL_TEXTURES, LEVEL_TEXT_SIZE), reason);
}

#define TEST_CHECK(test) cmocka_unit_test_setup(test, setup)

int main(void)
{
    const struct CMUnitTest level_check_tests[] = {
        TEST_CHECK(test_level_check_valid_level_accepted),
        TEST_CHECK(test_level_check_cut_map_rejected),
        TEST_CHECK(test_level_check_origin_rejected),
        TEST_CHECK(test_level_check_small_grid_rejected),
        TEST_CHECK(test_level_check_large_grid),
        TEST_CHECK(test_level_check_grid_past_the_end_rejected),
        TEST_CHECK(test_level_check_light_table_offset_rejected),
        TEST_CHECK(test_level_check_light_count_rejected),
        TEST_CHECK(test_level_check_cell_table_rejected),
        TEST_CHECK(test_level_check_overlap_rejected),
        TEST_CHECK(test_level_check_cells_before_lights_accepted),
        TEST_CHECK(test_level_check_word_past_the_cells_rejected),
        TEST_CHECK(test_level_check_cell_past_the_textures_rejected),
        TEST_CHECK(test_level_check_no_directional_light_rejected),
        TEST_CHECK(test_level_check_short_texture_table_rejected),
        TEST_CHECK(test_level_check_texture_number_rejected),
        TEST_CHECK(test_level_check_other_entry_rejected),
        TEST_CHECK(test_level_check_missing_texture_rejected),
    };

    return cmocka_run_group_tests(level_check_tests, NULL, NULL);
}
