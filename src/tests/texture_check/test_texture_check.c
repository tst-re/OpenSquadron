/**
 * @file test_texture_check.c
 * @brief Unit tests of halHelper_CheckTexture: which textures of models and texture files the game accepts.
 *
 * Every texture is in memory of exactly its size, so AddressSanitizer notices a check that reads past the end.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdlib.h>
#include <string.h>

#include "halHelper/texture_check.h"

#define RECORD_SIZE 52
#define AT_PIXELS 0x00
#define AT_ALPHA_MAP 0x04
#define AT_PALETTE 0x20
#define AT_NAME 0x24
#define AT_WIDTH 0x28
#define AT_HEIGHT 0x2A
#define AT_LEVELS 0x2C
#define AT_SCALE 0x2D
#define AT_FORMAT 0x2E

#define ALPHA 0x8000
#define MAP4 0x0800
#define MAP8 0x0400
#define ONE_LEVEL 0x1000

static const char NAME_ERROR[] = "texture name outside the file or too long";
static const char PIXEL_ERROR[] = "texture pixels outside the texture data";
static const char PALETTE_ERROR[] = "texture palette outside the texture data";
static const char MAP_ERROR[] = "texture alpha map outside the texture data";
static const char SCALE_ERROR[] = "texture size does not fit the scale of its alpha map";
static const char WIDTH_ERROR[] = "texture of this pixel class with an odd width";
static const char SIDE_ERROR[] = "texture with more than 1024 pixels on a side";

/* A texture under construction. The block that is under test is the last one in the file. */
struct texture
{
    uint8_t *data;
    uint32_t size;
};

static void put16(uint8_t *at, unsigned int value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

static void put32(uint8_t *at, uint32_t value)
{
    put16(at, value & 0xFFFF);
    put16(at + 2, value >> 16);
}

/* Adds a block and stores its offset in the record. */
static uint32_t add_block(struct texture *texture, int field, uint32_t size)
{
    uint32_t offset = texture->size;

    texture->size += size;
    texture->data = realloc(texture->data, texture->size);
    assert_non_null(texture->data);
    memset(texture->data + offset, 'x', size);
    put32(texture->data + field, offset);
    return offset;
}

static void add_name(struct texture *texture, uint32_t length)
{
    uint32_t offset = add_block(texture, AT_NAME, length + 1);

    texture->data[offset + length] = 0;
}

static struct texture start_texture(unsigned int format, unsigned int width, unsigned int height)
{
    struct texture texture = {calloc(1, RECORD_SIZE), RECORD_SIZE};

    assert_non_null(texture.data);
    put16(texture.data + AT_WIDTH, width);
    put16(texture.data + AT_HEIGHT, height);
    put16(texture.data + AT_FORMAT, format);
    texture.data[AT_LEVELS] = 1;
    return texture;
}

static const char *check(const struct texture *texture)
{
    return halHelper_CheckTexture(texture->data, texture->size, 0, RECORD_SIZE, HALHELPER_MAX_TEXTURE_NAME);
}

/* Checks the file as it is, and with the last byte cut off. */
static void assert_ends_exactly(struct texture *texture, const char *error)
{
    uint8_t *cut;

    assert_null(check(texture));
    cut = malloc(texture->size - 1);
    assert_non_null(cut);
    memcpy(cut, texture->data, texture->size - 1);
    assert_string_equal(halHelper_CheckTexture(cut, texture->size - 1, 0, RECORD_SIZE, HALHELPER_MAX_TEXTURE_NAME),
                        error);
    free(cut);
    free(texture->data);
}

struct pixel_class
{
    unsigned int format;
    uint32_t palette_size;
    uint32_t pixel_size; /* of 16 x 8 pixels */
};

static const struct pixel_class CLASSES[] = {
    {0, 48, 64}, {0 | ALPHA, 64, 64}, {1, 768, 128}, {1 | ALPHA, 1024, 128}, {2, 0, 256}, {2 | ALPHA, 0, 256},
    {3, 0, 384}, {3 | ALPHA, 0, 512}, {4, 0, 64},    {4 | ALPHA, 0, 128},    {5, 0, 128}, {5 | ALPHA, 0, 256},
};
#define CLASS_COUNT (sizeof(CLASSES) / sizeof(CLASSES[0]))

static void test_pixels_of_every_class_end_in_the_file(void **state)
{
    (void)state;

    for (size_t i = 0; i < CLASS_COUNT; ++i)
    {
        struct texture texture = start_texture(CLASSES[i].format, 16, 8);

        add_name(&texture, 4);

        if (CLASSES[i].palette_size != 0)
        {
            add_block(&texture, AT_PALETTE, CLASSES[i].palette_size);
        }

        add_block(&texture, AT_PIXELS, CLASSES[i].pixel_size);
        assert_ends_exactly(&texture, PIXEL_ERROR);
    }
}

static void test_palettes_end_in_the_file(void **state)
{
    (void)state;

    for (size_t i = 0; i < CLASS_COUNT && CLASSES[i].palette_size != 0; ++i)
    {
        struct texture texture = start_texture(CLASSES[i].format, 16, 8);

        add_name(&texture, 4);
        add_block(&texture, AT_PIXELS, CLASSES[i].pixel_size);
        add_block(&texture, AT_PALETTE, CLASSES[i].palette_size);
        assert_ends_exactly(&texture, PALETTE_ERROR);
    }
}

static void test_alpha_maps_end_in_the_file(void **state)
{
    static const struct
    {
        unsigned int format;
        int scale;
        uint32_t map_size; /* of 16 x 8 pixels */
    } maps[] = {
        {2 | MAP8, 0, 128}, {4 | MAP8, 0, 128}, {5 | MAP8, 0, 128}, {2 | MAP8, 1, 32}, {2 | MAP8, 3, 2},
        {2 | MAP4, 0, 64},  {4 | MAP4, 0, 64},  {5 | MAP4, 0, 64},  {2 | MAP4, 1, 16}, {2 | MAP4, 3, 1},
    };

    (void)state;

    for (size_t i = 0; i < sizeof(maps) / sizeof(maps[0]); ++i)
    {
        struct texture texture = start_texture(maps[i].format, 16, 8);

        texture.data[AT_SCALE] = (uint8_t)maps[i].scale;
        add_name(&texture, 4);
        add_block(&texture, AT_PIXELS, 256);
        add_block(&texture, AT_ALPHA_MAP, maps[i].map_size);
        assert_ends_exactly(&texture, MAP_ERROR);
    }
}

static void test_names_end_in_the_file(void **state)
{
    struct texture texture = start_texture(4, 16, 8);

    (void)state;
    add_block(&texture, AT_PIXELS, 64);
    add_name(&texture, 15);
    assert_ends_exactly(&texture, NAME_ERROR);
}

/* A model may have a name of 16 characters, a texture file one of 15. */
static void test_names_have_a_largest_length(void **state)
{
    (void)state;

    for (uint32_t length = 14; length <= 18; ++length)
    {
        struct texture texture = start_texture(4, 16, 8);
        const char *in_model;

        add_block(&texture, AT_PIXELS, 64);
        add_name(&texture, length);
        in_model = halHelper_CheckTexture(texture.data, texture.size, 0, RECORD_SIZE, HALHELPER_MAX_MODEL_TEXTURE_NAME);
        assert_int_equal(check(&texture) == NULL, length <= 15);
        assert_int_equal(in_model == NULL, length <= 16);
        free(texture.data);
    }
}

/* Offsets of 0, inside the record, at the end and far behind it. */
static void test_offsets_lie_in_the_data(void **state)
{
    static const uint32_t offsets[] = {0, 1, RECORD_SIZE - 1, 0x7FFFFFFF, 0x80000000u, 0xFFFFFFFFu};

    static const struct
    {
        int field;
        const char *error;
    } fields[] = {
        {AT_PIXELS, PIXEL_ERROR}, {AT_PALETTE, PALETTE_ERROR}, {AT_NAME, NAME_ERROR}, {AT_ALPHA_MAP, MAP_ERROR}};

    (void)state;

    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i)
    {
        struct texture texture = start_texture(fields[i].field == AT_ALPHA_MAP ? 2 | MAP8 : 0, 16, 8);

        add_name(&texture, 4);
        add_block(&texture, AT_PALETTE, 48);
        add_block(&texture, AT_ALPHA_MAP, 128);
        add_block(&texture, AT_PIXELS, 256);
        assert_null(check(&texture));

        for (size_t k = 0; k < sizeof(offsets) / sizeof(offsets[0]); ++k)
        {
            put32(texture.data + fields[i].field, offsets[k]);
            assert_string_equal(check(&texture), fields[i].error);
        }

        put32(texture.data + fields[i].field, texture.size);
        assert_string_equal(check(&texture), fields[i].error);
        free(texture.data);
    }
}

/* The size, class and levels of a texture that has room for everything. */
static const char *check_values(unsigned int format, unsigned int width, unsigned int height, int scale, int levels)
{
    struct texture texture = start_texture(format, width, height);
    const char *error;

    texture.data[AT_SCALE] = (uint8_t)scale;
    texture.data[AT_LEVELS] = (uint8_t)levels;
    add_name(&texture, 4);
    add_block(&texture, AT_PALETTE, 1024);
    add_block(&texture, AT_PIXELS, 4 * 1100 * 1100);
    put32(texture.data + AT_ALPHA_MAP, RECORD_SIZE + 5);
    error = check(&texture);
    free(texture.data);
    return error;
}

static void test_sizes(void **state)
{
    (void)state;
    assert_string_equal(check_values(4, 0, 8, 0, 1), "texture without pixels");
    assert_string_equal(check_values(4, 8, 0, 0, 1), "texture without pixels");
    assert_null(check_values(4, 1, 1, 0, 1));
    assert_null(check_values(3 | ALPHA, 1024, 1024, 0, 1));
    assert_string_equal(check_values(4, 1025, 8, 0, 1), SIDE_ERROR);
    assert_string_equal(check_values(4, 8, 1025, 0, 1), SIDE_ERROR);
    assert_string_equal(check_values(4, 0xFFFF, 0xFFFF, 0, 1), SIDE_ERROR);
}

static void test_classes_and_levels(void **state)
{
    (void)state;

    for (unsigned int pixel_class = 6; pixel_class < 16; ++pixel_class)
    {
        assert_string_equal(check_values(pixel_class, 8, 8, 0, 1), "unknown texture pixel class");
    }

    assert_string_equal(check_values(4, 8, 8, 0, 0), "texture with more than one level");
    assert_string_equal(check_values(4, 8, 8, 0, 2), "texture with more than one level");
    assert_null(check_values(4 | ONE_LEVEL, 8, 8, 0, 2));
}

/* The renderer writes the enlarged map into a buffer of the size of the texture. */
static void test_alpha_map_scale_divides_the_size(void **state)
{
    (void)state;
    assert_null(check_values(2 | MAP8, 24, 8, 3, 1));
    assert_string_equal(check_values(2 | MAP8, 20, 8, 3, 1), SCALE_ERROR);
    assert_string_equal(check_values(2 | MAP8, 24, 12, 3, 1), SCALE_ERROR);
    assert_string_equal(check_values(2 | MAP8, 8, 8, 31, 1), SCALE_ERROR);
    assert_null(check_values(2 | MAP8, 7, 7, 0, 1));

    /* A byte has two values: the width is a multiple of twice the scale. */
    assert_null(check_values(2 | MAP4, 32, 8, 3, 1));
    assert_string_equal(check_values(2 | MAP4, 24, 8, 3, 1), SCALE_ERROR);
    assert_string_equal(check_values(2 | MAP4, 7, 8, 0, 1), SCALE_ERROR);
    assert_null(check_values(2 | MAP4, 8, 7, 0, 1));

    /* With both flags the renderer takes 4 bits. The other classes have no map. */
    assert_string_equal(check_values(2 | MAP4 | MAP8, 24, 8, 3, 1), SCALE_ERROR);
    assert_null(check_values(1 | MAP8, 7, 7, 3, 1));
    assert_null(check_values(3 | MAP4, 7, 7, 3, 1));
}

/* The renderer reads these classes two pixels at a time. */
static void test_odd_widths(void **state)
{
    (void)state;
    assert_string_equal(check_values(5, 7, 8, 0, 1), WIDTH_ERROR);
    assert_null(check_values(5, 8, 7, 0, 1));
    assert_null(check_values(5 | ALPHA, 7, 7, 0, 1));
    assert_string_equal(check_values(4 | MAP8, 7, 8, 0, 1), WIDTH_ERROR);
    assert_null(check_values(4, 7, 7, 0, 1));
    assert_null(check_values(4 | ALPHA, 7, 7, 0, 1));
    assert_null(check_values(0, 7, 7, 0, 1));
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_pixels_of_every_class_end_in_the_file),
        cmocka_unit_test(test_palettes_end_in_the_file),
        cmocka_unit_test(test_alpha_maps_end_in_the_file),
        cmocka_unit_test(test_names_end_in_the_file),
        cmocka_unit_test(test_names_have_a_largest_length),
        cmocka_unit_test(test_offsets_lie_in_the_data),
        cmocka_unit_test(test_sizes),
        cmocka_unit_test(test_classes_and_levels),
        cmocka_unit_test(test_alpha_map_scale_divides_the_size),
        cmocka_unit_test(test_odd_widths),
    };

    return cmocka_run_group_tests_name("texture_check", tests, NULL, NULL);
}
