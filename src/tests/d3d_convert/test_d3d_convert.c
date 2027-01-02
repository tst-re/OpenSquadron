/**
 * @file test_d3d_convert.c
 * @brief Unit tests of the converters for textures with 24-bit and 32-bit pixels: a texture that is larger than its
 *        picture is filled with the edge of the picture.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <string.h>

#include "hal/convert.h"
#include "internal/d3d_internal.h"

#define TEST_TEXTURE_WIDTH 16
#define TEST_TEXTURE_HEIGHT 8
#define TEST_MARGIN 32
#define TEST_MARGIN_VALUE 0xA5A5A5A5u

static uint8_t g_source[4 * TEST_TEXTURE_WIDTH * TEST_TEXTURE_HEIGHT];
static uint32_t g_memory[TEST_MARGIN + TEST_TEXTURE_WIDTH * TEST_TEXTURE_HEIGHT + TEST_MARGIN];

static uint32_t *const g_texture = g_memory + TEST_MARGIN;

/* Pixel of the picture as A8R8G8B8; without alpha it is opaque. */
static uint32_t picture_pixel(int pixel_size, int width, int x, int y)
{
    const uint8_t *pixel = g_source + pixel_size * (y * width + x);
    uint32_t alpha = pixel_size == 4 ? pixel[3] : 0xFF;

    return alpha << 24 | (uint32_t)pixel[0] << 16 | (uint32_t)pixel[1] << 8 | pixel[2];
}

static void assert_filled(int pixel_size, int width, int height)
{
    const uint32_t *end;

    for (size_t i = 0; i < sizeof(g_source); ++i)
    {
        g_source[i] = (uint8_t)(i * 7 + 1);
    }

    for (size_t i = 0; i < sizeof(g_memory) / sizeof(*g_memory); ++i)
    {
        g_memory[i] = TEST_MARGIN_VALUE;
    }

    if (pixel_size == 4)
    {
        end = d3d_ConvRGBA32_32bpp_57F5A0(g_texture, TEST_TEXTURE_WIDTH, TEST_TEXTURE_HEIGHT, g_source, (uint16_t)width,
                                          (uint16_t)height, 16, 8, 8, 8, 0, 8, 24, 8, NULL);
    }
    else
    {
        end = d3d_ConvRGB24_32bpp_57F260(g_texture, TEST_TEXTURE_WIDTH, TEST_TEXTURE_HEIGHT, g_source, (uint16_t)width,
                                         (uint16_t)height, 16, 8, 8, 8, 0, 8, 24, 8, NULL);
    }

    for (int i = 0; i < TEST_TEXTURE_WIDTH * TEST_TEXTURE_HEIGHT; ++i)
    {
        int x = i % TEST_TEXTURE_WIDTH;
        int y = i / TEST_TEXTURE_WIDTH;

        assert_int_equal(g_texture[i],
                         picture_pixel(pixel_size, width, x < width ? x : width - 1, y < height ? y : height - 1));
    }

    assert_ptr_equal(end, g_texture + TEST_TEXTURE_WIDTH * TEST_TEXTURE_HEIGHT);

    for (int i = 0; i < TEST_MARGIN; ++i)
    {
        assert_int_equal(g_memory[i], TEST_MARGIN_VALUE);
        assert_int_equal(end[i], TEST_MARGIN_VALUE);
    }
}

static void test_d3d_convert_rgb_texture_is_filled_with_the_edge(void **state)
{
    (void)state;
    assert_filled(3, TEST_TEXTURE_WIDTH, TEST_TEXTURE_HEIGHT);
    assert_filled(3, TEST_TEXTURE_WIDTH, 5);
    assert_filled(3, 9, TEST_TEXTURE_HEIGHT);
    assert_filled(3, 1, 1);
}

static void test_d3d_convert_rgba_texture_is_filled_with_the_edge(void **state)
{
    (void)state;
    assert_filled(4, TEST_TEXTURE_WIDTH, TEST_TEXTURE_HEIGHT);
    assert_filled(4, TEST_TEXTURE_WIDTH, 5);
    assert_filled(4, 9, TEST_TEXTURE_HEIGHT);
    assert_filled(4, 1, 1);
}

/* The same with pixels of 16 bits: A4R4G4B4. */
static void assert_filled_16_bits(int width, int height)
{
    static uint16_t memory[TEST_MARGIN + TEST_TEXTURE_WIDTH * TEST_TEXTURE_HEIGHT + TEST_MARGIN];
    uint16_t *texture = memory + TEST_MARGIN;
    const char *end;

    for (size_t i = 0; i < sizeof(g_source); ++i)
    {
        g_source[i] = (uint8_t)(i * 7 + 1);
    }

    memset(memory, 0xA5, sizeof(memory));
    end = hal_ConvRGBA32_16bpp_57F430(TEST_TEXTURE_WIDTH, (char *)texture, 0, TEST_TEXTURE_HEIGHT, g_source,
                                      (uint16_t)width, (uint16_t)height, 8, 4, 4, 4, 0, 4, 12, 4, NULL);

    for (int i = 0; i < TEST_TEXTURE_WIDTH * TEST_TEXTURE_HEIGHT; ++i)
    {
        int x = i % TEST_TEXTURE_WIDTH;
        int y = i / TEST_TEXTURE_WIDTH;
        uint32_t pixel = picture_pixel(4, width, x < width ? x : width - 1, y < height ? y : height - 1);

        assert_int_equal(texture[i],
                         (pixel >> 16 & 0xF000) | (pixel >> 12 & 0xF00) | (pixel >> 8 & 0xF0) | (pixel >> 4 & 0xF));
    }

    assert_ptr_equal(end, texture + TEST_TEXTURE_WIDTH * TEST_TEXTURE_HEIGHT);

    for (int i = 0; i < TEST_MARGIN; ++i)
    {
        assert_int_equal(memory[i], 0xA5A5);
        assert_int_equal(texture[TEST_TEXTURE_WIDTH * TEST_TEXTURE_HEIGHT + i], 0xA5A5);
    }
}

static void test_d3d_convert_rgba_texture_of_16_bits_is_filled_with_the_edge(void **state)
{
    (void)state;
    assert_filled_16_bits(TEST_TEXTURE_WIDTH, TEST_TEXTURE_HEIGHT);
    assert_filled_16_bits(TEST_TEXTURE_WIDTH, 5);
    assert_filled_16_bits(9, TEST_TEXTURE_HEIGHT);
    assert_filled_16_bits(1, 1);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_d3d_convert_rgb_texture_is_filled_with_the_edge),
        cmocka_unit_test(test_d3d_convert_rgba_texture_is_filled_with_the_edge),
        cmocka_unit_test(test_d3d_convert_rgba_texture_of_16_bits_is_filled_with_the_edge),
    };

    return cmocka_run_group_tests_name("d3d_convert", tests, NULL, NULL);
}
