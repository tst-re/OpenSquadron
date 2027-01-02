/**
 * @file test_jpeg_resource.c
 * @brief Unit tests of the JPEG pictures of DATA.DAT: loading, tiles, freeing and every kind of error.
 *
 * The test makes its own pictures (jpeg_test_file.h). A picture that is refused has to give back all its memory and all
 * handles of gsys. gsys takes its memory from Windows as one block, so AddressSanitizer does not see an access inside
 * it; the buffer for a tile has a margin that must not change.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gsys_test_session.h"
#include "jpeg_test_file.h"

#include "gsys/memory.h"
#include "ijg/ijg.h"

/* The largest tile of a test, and the margin around the buffer. */
#define TEST_TILE_WIDTH 64
#define TEST_TILE_HEIGHT 32
#define TEST_MARGIN 256
#define TEST_MARGIN_VALUE 0xA5

/* Free memory up to which each number of bytes is tried in turn, and the step above it. */
#define TEST_MEMORY_STEP 512

extern int game_DataResourceId_7051F0;

static struct test_jpeg_file g_file;
static struct test_gsys_archive g_archive;
static struct jpeg_load_error g_error;
static uint8_t g_buffer[TEST_MARGIN + TEST_TILE_WIDTH * TEST_TILE_HEIGHT * 3 + TEST_MARGIN];
static int g_free_memory;

static uint8_t *const g_tile = g_buffer + TEST_MARGIN;

/* Pictures */

/* 64 x 32 pixels in grey; every block has its own value. */
static struct test_jpeg_picture grey_picture(void)
{
    struct test_jpeg_picture picture = {
        .marker = TEST_JPEG_BASELINE,
        .width = 64,
        .height = 32,
        .components = 1,
        .adobe_transform = TEST_JPEG_NO_ADOBE,
        .pattern = true,
    };

    return picture;
}

static struct test_jpeg_picture color_picture(int sampling, int width, int height)
{
    struct test_jpeg_picture picture = grey_picture();

    picture.components = 3;
    picture.sampling = sampling;
    picture.width = width;
    picture.height = height;

    return picture;
}

/* Writes an archive with the file as it is now and registers its package. */
static void write_file(void)
{
    static struct test_gsys_package package;

    test_gsys_StopManager();
    test_gsys_InitPackage(&package);
    test_gsys_AddFile(&package, "picture", g_file.data, g_file.size);
    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "data", &package);
    assert_true(test_gsys_WriteArchive(&g_archive));
    assert_true(test_gsys_StartManager());
    game_DataResourceId_7051F0 = gsys_RegisterResource_586B90("data");
    assert_int_equal(game_DataResourceId_7051F0, 0);
    g_free_memory = gsys_GetCurrentFreeMemory_584B00();
}

static void write_picture(const struct test_jpeg_picture *picture)
{
    test_jpeg_Make(&g_file, picture);
    write_file();
}

static int group_setup(void **state)
{
    (void)state;
    return test_gsys_StartSession() ? 0 : -1;
}

static int group_teardown(void **state)
{
    (void)state;
    test_gsys_StopSession();
    return 0;
}

/* Calls */

static jpeg_load_params tile_params(int width, int height, enum jpeg_format format)
{
    jpeg_load_params params = {.width = (uint16_t)width, .height = (uint16_t)height, .format = format};

    return params;
}

static jpeg_lib_state *load(const char *path, const jpeg_load_params *params)
{
    g_error.code = JPEG_LOAD_BAD_PARAMETER;
    return jpeg_LoadFromResource_436520(path, params, &g_error, test_gsys_Thread());
}

static int free_handles(void)
{
    int handles[GSYS_RESOURCE_HANDLE_COUNT];
    int count = 0;

    while (count < GSYS_RESOURCE_HANDLE_COUNT)
    {
        handles[count] = gsys_LoadResource_586E60(test_gsys_Thread(), NULL, game_DataResourceId_7051F0, "picture", 0);

        if (handles[count] < 0)
        {
            break;
        }

        ++count;
    }

    for (int i = 0; i < count; ++i)
    {
        gsys_UnloadResource_5872D0(test_gsys_Thread(), handles[i]);
    }

    return count;
}

static void assert_nothing_kept(void)
{
    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), g_free_memory);
    assert_int_equal(free_handles(), GSYS_RESOURCE_HANDLE_COUNT);
}

/* Takes the next tile and checks that only its own bytes were written. */
static int next_tile(jpeg_lib_state *picture, const jpeg_load_params *params)
{
    int size = params->width * params->height * (params->format == JPEG_FORMAT_RGB24 ? 3 : 1);
    int result;

    memset(g_buffer, TEST_MARGIN_VALUE, sizeof(g_buffer));
    result = jpeg_lib_DecodeScanlines_43840B(picture, g_tile);

    for (int i = 0; i < TEST_MARGIN; ++i)
    {
        assert_int_equal(g_buffer[i], TEST_MARGIN_VALUE);
        assert_int_equal(g_tile[size + i], TEST_MARGIN_VALUE);
    }

    return result;
}

static int rgb24(int red, int green, int blue)
{
    return red << 16 | green << 8 | blue;
}

static int pixel_at(const uint8_t *pixels, enum jpeg_format format, int index)
{
    const uint8_t *pixel = pixels + (format == JPEG_FORMAT_RGB24 ? 3 : 1) * index;

    return format == JPEG_FORMAT_RGB24 ? rgb24(pixel[0], pixel[1], pixel[2]) : pixel[0];
}

static int tile_pixel(const jpeg_load_params *params, int column, int row)
{
    return pixel_at(g_tile, params->format, row * params->width + column);
}

static void assert_refused(enum jpeg_load_result code, const char *reason)
{
    jpeg_load_params params = tile_params(TEST_TILE_WIDTH, TEST_TILE_HEIGHT, JPEG_FORMAT_RGB24);

    assert_null(load("picture", &params));
    assert_int_equal(g_error.code, code);
    assert_string_not_equal(g_error.message, "");
    assert_non_null(strstr(g_error.message, reason));
    assert_nothing_kept();
}

static void assert_picture_refused(const struct test_jpeg_picture *picture, enum jpeg_load_result code,
                                   const char *reason)
{
    write_picture(picture);
    assert_refused(code, reason);
}

/* Expected pixels */

static int limit(int value)
{
    return value < 0 ? 0 : value > 255 ? 255 : value;
}

/* Pixel of a color picture where the color does not change around it. */
static int expected_color(const struct test_jpeg_picture *picture, int x, int y)
{
    int h = picture->sampling >> 4;
    int v = picture->sampling & 0xF;
    int brightness = test_jpeg_Value(picture, 0, x / 8, y / 8);
    int cb = test_jpeg_Value(picture, 1, x / (8 * h), y / (8 * v)) - 128;
    int cr = test_jpeg_Value(picture, 2, x / (8 * h), y / (8 * v)) - 128;

    /* 16.16, as the tables of the library. */
    return rgb24(limit(brightness + ((cr * 91881 + 0x8000) >> 16)),
                 limit(brightness + ((-cr * 46802 - cb * 22554 + 0x8000) >> 16)),
                 limit(brightness + ((cb * 116130 + 0x8000) >> 16)));
}

static bool is_inside_color_block(const struct test_jpeg_picture *picture, int x, int y)
{
    int column = x / (picture->sampling >> 4) % 8;
    int row = y / (picture->sampling & 0xF) % 8;

    return column > 0 && column < 7 && row > 0 && row < 7;
}

/* All tiles of a color picture; every pixel is compared whose neighbors have the same color. */
static void assert_color_tiles(const struct test_jpeg_picture *picture, int tile_width, int tile_height)
{
    jpeg_load_params params = tile_params(tile_width, tile_height, JPEG_FORMAT_RGB24);
    jpeg_lib_state *state;
    int compared = 0;

    write_picture(picture);
    state = load("picture", &params);
    assert_non_null(state);
    assert_int_equal(g_error.code, JPEG_LOAD_OK);

    for (int top = 0; top < picture->height; top += tile_height)
    {
        for (int left = 0; left < picture->width; left += tile_width)
        {
            assert_int_equal(next_tile(state, &params), 1);

            for (int row = 0; row < tile_height; ++row)
            {
                for (int column = 0; column < tile_width; ++column)
                {
                    if (is_inside_color_block(picture, left + column, top + row))
                    {
                        assert_int_equal(tile_pixel(&params, column, row),
                                         expected_color(picture, left + column, top + row));
                        ++compared;
                    }
                }
            }
        }
    }

    assert_true(compared * 4 > picture->width * picture->height);
    jpeg_lib_FreeState_436B08(state);
    assert_nothing_kept();
}

/* The library decodes the file on its own. The caller frees the pixels. */
static uint8_t *decode_with_library(enum jpeg_format format)
{
    struct jpeg_decompress_struct cinfo;
    struct jpeg_error_mgr error;
    uint8_t *pixels;
    int stride;

    cinfo.err = jpeg_std_error(&error);
    jpeg_create_decompress(&cinfo);
    jpeg_mem_src(&cinfo, g_file.data, (unsigned long)g_file.size);
    assert_int_equal(jpeg_read_header(&cinfo, TRUE), JPEG_HEADER_OK);
    cinfo.out_color_space = format == JPEG_FORMAT_RGB24 ? JCS_RGB : JCS_GRAYSCALE;
    assert_true(jpeg_start_decompress(&cinfo));
    stride = (int)cinfo.output_width * cinfo.output_components;
    pixels = malloc((size_t)stride * cinfo.output_height);
    assert_non_null(pixels);

    while (cinfo.output_scanline < cinfo.output_height)
    {
        JSAMPROW row = pixels + stride * (int)cinfo.output_scanline;

        assert_int_equal(jpeg_read_scanlines(&cinfo, &row, 1), 1);
    }

    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);

    return pixels;
}

/* Every pixel of every tile is that of the library, whatever the tiles are. */
static void assert_tiles_of_library(const struct test_jpeg_picture *picture, int tile_width, int tile_height,
                                    enum jpeg_format format)
{
    jpeg_load_params params = tile_params(tile_width, tile_height, format);
    jpeg_lib_state *loaded;
    uint8_t *expected;

    write_picture(picture);
    expected = decode_with_library(format);
    loaded = load("picture", &params);
    assert_non_null(loaded);

    for (int top = 0; top < picture->height; top += tile_height)
    {
        for (int left = 0; left < picture->width; left += tile_width)
        {
            assert_int_equal(next_tile(loaded, &params), 1);

            for (int i = 0; i < tile_width * tile_height; ++i)
            {
                int index = (top + i / tile_width) * picture->width + left + i % tile_width;

                assert_int_equal(pixel_at(g_tile, format, i), pixel_at(expected, format, index));
            }
        }
    }

    free(expected);
    jpeg_lib_FreeState_436B08(loaded);
    assert_nothing_kept();
}

/* Pictures that are loaded */

static void test_jpeg_resource_grey_tiles_have_the_brightness(void **state)
{
    static const int sizes[][2] = {{64, 32}, {32, 16}, {64, 8}};
    struct test_jpeg_picture picture = grey_picture();

    (void)state;
    picture.height = 64;
    write_picture(&picture);

    for (int i = 0; i < 3; ++i)
    {
        jpeg_load_params params = tile_params(sizes[i][0], sizes[i][1], JPEG_FORMAT_GREY8);
        jpeg_lib_state *loaded = load("picture", &params);
        int width = 0;
        int height = 0;

        assert_non_null(loaded);
        jpeg_lib_GetSize(loaded, &width, &height);
        assert_int_equal(width, picture.width);
        assert_int_equal(height, picture.height);

        for (int top = 0; top < picture.height; top += params.height)
        {
            for (int left = 0; left < picture.width; left += params.width)
            {
                assert_int_equal(next_tile(loaded, &params), 1);

                for (int pixel = 0; pixel < params.width * params.height; ++pixel)
                {
                    int x = left + pixel % params.width;
                    int y = top + pixel / params.width;

                    assert_int_equal(g_tile[pixel], test_jpeg_Value(&picture, 0, x / 8, y / 8));
                }
            }
        }

        jpeg_lib_FreeState_436B08(loaded);
        assert_nothing_kept();
    }
}

/* Tiles of 30 and 20 rows cut through the blocks. */
static void test_jpeg_resource_color_tiles_are_right_for_every_sampling(void **state)
{
    static const int samplings[] = {0x11, 0x21, 0x12, 0x22};

    (void)state;

    for (int i = 0; i < 4; ++i)
    {
        struct test_jpeg_picture picture = color_picture(samplings[i], 128, 64);

        assert_color_tiles(&picture, 64, 32);
        picture.height = 60;
        assert_color_tiles(&picture, 64, 30);
        assert_color_tiles(&picture, 64, 20);
    }
}

static void test_jpeg_resource_progressive_exif_and_restart_are_read(void **state)
{
    struct test_jpeg_picture picture = color_picture(0x22, 128, 64);

    (void)state;
    picture.exif = true;
    assert_color_tiles(&picture, 64, 32);
    picture.restart = 1;
    assert_color_tiles(&picture, 64, 32);
    picture.restart = 0;
    picture.marker = TEST_JPEG_PROGRESSIVE;
    picture.ac_scans = 1;
    assert_color_tiles(&picture, 64, 32);
}

static void test_jpeg_resource_rgb_and_grey_become_colors(void **state)
{
    jpeg_load_params params = tile_params(64, 32, JPEG_FORMAT_RGB24);
    struct test_jpeg_picture picture = color_picture(0x11, 64, 32);

    (void)state;

    for (int grey = 0; grey < 2; ++grey)
    {
        jpeg_lib_state *loaded;

        picture.adobe_transform = grey ? TEST_JPEG_NO_ADOBE : 0;
        picture.components = grey ? 1 : 3;
        write_picture(&picture);
        loaded = load("picture", &params);
        assert_non_null(loaded);
        assert_int_equal(next_tile(loaded, &params), 1);

        for (int i = 0; i < 64 * 32; ++i)
        {
            int x = i % 64 / 8;
            int y = i / 64 / 8;

            assert_int_equal(tile_pixel(&params, i % 64, i / 64),
                             rgb24(test_jpeg_Value(&picture, 0, x, y), test_jpeg_Value(&picture, grey ? 0 : 1, x, y),
                                   test_jpeg_Value(&picture, grey ? 0 : 2, x, y)));
        }

        jpeg_lib_FreeState_436B08(loaded);
    }
}

static void test_jpeg_resource_tiles_are_the_picture_of_the_library(void **state)
{
    static const int samplings[] = {0x11, 0x21, 0x12, 0x22, 0x41};

    (void)state;

    for (int i = 0; i < 5; ++i)
    {
        struct test_jpeg_picture picture = color_picture(samplings[i], 128, 60);

        assert_tiles_of_library(&picture, 64, 30, JPEG_FORMAT_RGB24);
        assert_tiles_of_library(&picture, 64, 20, JPEG_FORMAT_RGB24);
        assert_tiles_of_library(&picture, 32, 10, JPEG_FORMAT_GREY8);
    }
}

static void test_jpeg_resource_rgb_picture_gives_grey_tiles(void **state)
{
    struct test_jpeg_picture picture = color_picture(0x11, 64, 32);

    (void)state;
    picture.adobe_transform = 0;
    assert_tiles_of_library(&picture, 32, 16, JPEG_FORMAT_GREY8);
}

static void test_jpeg_resource_quantization_values_of_16_bits_are_read(void **state)
{
    struct test_jpeg_picture picture = color_picture(0x22, 128, 64);

    (void)state;
    picture.wide_quant = true;
    assert_color_tiles(&picture, 64, 32);
}

/* A picture of 160 x 80 pixels in a view of 128 x 64: a tile covers 80 x 40 pixels. */
static void test_jpeg_resource_view_scales_the_picture(void **state)
{
    jpeg_load_params params = tile_params(64, 32, JPEG_FORMAT_GREY8);
    struct test_jpeg_picture picture = grey_picture();
    jpeg_lib_state *loaded;

    (void)state;
    picture.width = 160;
    picture.height = 80;
    params.view_width = 128;
    params.view_height = 64;
    write_picture(&picture);
    loaded = load("picture", &params);
    assert_non_null(loaded);

    for (int tile = 0; tile < 4; ++tile)
    {
        assert_int_equal(next_tile(loaded, &params), 1);

        for (int i = 0; i < 64 * 32; ++i)
        {
            int x = tile % 2 * 80 + i % 64 * 160 / 128;
            int y = tile / 2 * 40 + i / 64 * 80 / 64;

            assert_int_equal(g_tile[i], test_jpeg_Value(&picture, 0, x / 8, y / 8));
        }
    }

    assert_int_equal(next_tile(loaded, &params), 0);
    jpeg_lib_FreeState_436B08(loaded);
}

/* A picture of 128 x 80 pixels in a view of 256 x 160. */
static void test_jpeg_resource_view_enlarges_a_color_picture(void **state)
{
    static const int samplings[] = {0x11, 0x22};
    jpeg_load_params params = tile_params(64, 32, JPEG_FORMAT_RGB24);

    (void)state;
    params.view_width = 256;
    params.view_height = 160;

    for (int i = 0; i < 2; ++i)
    {
        struct test_jpeg_picture picture = color_picture(samplings[i], 128, 80);
        jpeg_lib_state *loaded;

        write_picture(&picture);
        loaded = load("picture", &params);
        assert_non_null(loaded);
        assert_int_equal(next_tile(loaded, &params), 1);

        /* 6 x 6 pixels of the picture, all in the first block. */
        for (int row = 0; row < 12; ++row)
        {
            for (int column = 0; column < 12; ++column)
            {
                assert_int_equal(tile_pixel(&params, column, row), expected_color(&picture, column / 2, row / 2));
            }
        }

        jpeg_lib_FreeState_436B08(loaded);
        assert_nothing_kept();
    }
}

static void test_jpeg_resource_tiles_below_the_picture_are_black(void **state)
{
    static const enum jpeg_format formats[] = {JPEG_FORMAT_RGB24, JPEG_FORMAT_GREY8};
    struct test_jpeg_picture picture = grey_picture();

    (void)state;
    write_picture(&picture);

    for (int i = 0; i < 2; ++i)
    {
        jpeg_load_params params = tile_params(64, 32, formats[i]);
        jpeg_lib_state *loaded = load("picture", &params);

        assert_non_null(loaded);
        assert_int_equal(next_tile(loaded, &params), 1);

        for (int more = 0; more < 3; ++more)
        {
            assert_int_equal(next_tile(loaded, &params), 0);

            for (int pixel = 0; pixel < 64 * 32; ++pixel)
            {
                assert_int_equal(tile_pixel(&params, pixel % 64, pixel / 64), 0);
            }
        }

        jpeg_lib_FreeState_436B08(loaded);
        assert_nothing_kept();
    }
}

/* Files that are refused */

static void test_jpeg_resource_file_errors_are_reported(void **state)
{
    jpeg_load_params params = tile_params(64, 32, JPEG_FORMAT_RGB24);
    struct test_jpeg_picture picture = grey_picture();

    (void)state;
    write_picture(&picture);
    assert_null(load("missing", &params));
    assert_int_equal(g_error.code, JPEG_LOAD_NOT_FOUND);
    assert_nothing_kept();

    assert_true(test_gsys_LockData(0, TEST_MAX_ARCHIVE));
    assert_null(load("picture", &params));
    test_gsys_UnlockData();
    assert_int_equal(g_error.code, JPEG_LOAD_READ_FAILED);
    assert_nothing_kept();
}

static void test_jpeg_resource_wrong_parameters_are_refused(void **state)
{
    jpeg_load_params params = tile_params(64, 32, JPEG_FORMAT_RGB24);
    struct test_jpeg_picture picture = grey_picture();

    (void)state;
    write_picture(&picture);
    params.format = 2; /* The 5-bit tiles of the original. */
    assert_null(load("picture", &params));
    assert_int_equal(g_error.code, JPEG_LOAD_BAD_PARAMETER);
    params = tile_params(0, 32, JPEG_FORMAT_RGB24);
    assert_null(load("picture", &params));
    assert_int_equal(g_error.code, JPEG_LOAD_BAD_PARAMETER);
    params = tile_params(64, 32, JPEG_FORMAT_RGB24);
    params.view_width = 64;
    assert_null(load("picture", &params));
    assert_int_equal(g_error.code, JPEG_LOAD_BAD_PARAMETER);
    assert_nothing_kept();
}

static void test_jpeg_resource_wrong_size_is_refused(void **state)
{
    jpeg_load_params params = tile_params(64, 32, JPEG_FORMAT_RGB24);
    struct test_jpeg_picture picture = grey_picture();

    (void)state;
    picture.width = 72;
    assert_picture_refused(&picture, JPEG_LOAD_BAD_SIZE, "72 x 32 pixels do not divide");
    picture.width = 64;
    picture.height = 40;
    assert_picture_refused(&picture, JPEG_LOAD_BAD_SIZE, "64 x 40 pixels do not divide");
    picture.height = 32;
    write_picture(&picture);
    params.view_width = 160;
    params.view_height = 80;
    assert_null(load("picture", &params));
    assert_int_equal(g_error.code, JPEG_LOAD_BAD_SIZE);
    assert_nothing_kept();
    picture.header_width = JPEG_MAX_PICTURE_SIDE + 64;
    assert_picture_refused(&picture, JPEG_LOAD_BAD_SIZE, "at most 1024 x 1024");
    picture.header_width = 65472;
    picture.header_height = 65472;
    assert_picture_refused(&picture, JPEG_LOAD_BAD_SIZE, "at most 1024 x 1024");
}

static void test_jpeg_resource_wrong_colors_are_refused(void **state)
{
    struct test_jpeg_picture picture = color_picture(0x11, 64, 32);

    (void)state;
    picture.components = 4;
    assert_picture_refused(&picture, JPEG_LOAD_BAD_PICTURE, "only pictures in color");
    picture.components = 3;
    picture.precision = 12;
    assert_picture_refused(&picture, JPEG_LOAD_BAD_PICTURE, "samples with 12 bits");
    picture.precision = 0;
    picture.marker = TEST_JPEG_PROGRESSIVE;
    picture.no_colors = true;
    assert_picture_refused(&picture, JPEG_LOAD_BAD_PICTURE, "a color of the picture has no data");
}

static void test_jpeg_resource_cut_file_is_refused(void **state)
{
    struct test_jpeg_picture picture = color_picture(0x21, 64, 32);
    int whole;

    (void)state;

    for (int progressive = 0; progressive < 2; ++progressive)
    {
        picture.marker = progressive ? TEST_JPEG_PROGRESSIVE : TEST_JPEG_BASELINE;
        picture.ac_scans = progressive;
        test_jpeg_Make(&g_file, &picture);
        whole = g_file.size;

        for (g_file.size = 1; g_file.size < whole; ++g_file.size)
        {
            write_file();
            assert_refused(JPEG_LOAD_BAD_PICTURE, "");
        }
    }
}

/* Every byte with a few other values: the picture is refused or decoded, and nothing is kept. */
static void test_jpeg_resource_damaged_byte_does_no_harm(void **state)
{
    static const uint8_t values[] = {0x00, 0x01, 0x7F, 0xFF};
    jpeg_load_params params = tile_params(64, 32, JPEG_FORMAT_RGB24);
    struct test_jpeg_picture picture = color_picture(0x22, 64, 32);
    int refused = 0;

    (void)state;
    test_jpeg_Make(&g_file, &picture);

    for (int at = 0; at < g_file.size; ++at)
    {
        uint8_t right = g_file.data[at];

        for (int i = 0; i < 4; ++i)
        {
            jpeg_lib_state *loaded;

            g_file.data[at] = values[i];
            write_file();
            loaded = load("picture", &params);

            if (loaded != NULL)
            {
                next_tile(loaded, &params);
                next_tile(loaded, &params);
                jpeg_lib_FreeState_436B08(loaded);
            }
            else
            {
                assert_string_not_equal(g_error.message, "");
                ++refused;
            }

            assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), g_free_memory);
        }

        g_file.data[at] = right;
    }

    assert_true(refused > g_file.size);
}

/* The memory runs out at every allocation of the decoder in turn. */
static void test_jpeg_resource_too_little_memory_is_reported(void **state)
{
    jpeg_load_params params = tile_params(64, 32, JPEG_FORMAT_RGB24);
    struct test_jpeg_picture picture = color_picture(0x21, 64, 32);
    int failures = 0;

    (void)state;
    write_picture(&picture);

    for (int available = 0;; available += TEST_MEMORY_STEP)
    {
        void *block = gsys_Malloc_5846F0((unsigned int)(g_free_memory - available), 0);
        jpeg_lib_state *loaded;

        assert_non_null(block);
        loaded = load("picture", &params);
        jpeg_lib_FreeState_436B08(loaded);
        gsys_free_584960(block);
        assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), g_free_memory);

        if (loaded != NULL)
        {
            break;
        }

        assert_int_equal(g_error.code, JPEG_LOAD_NO_MEMORY);
        ++failures;
    }

    assert_true(failures > 10);
    assert_nothing_kept();
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_jpeg_resource_grey_tiles_have_the_brightness),
        cmocka_unit_test(test_jpeg_resource_color_tiles_are_right_for_every_sampling),
        cmocka_unit_test(test_jpeg_resource_progressive_exif_and_restart_are_read),
        cmocka_unit_test(test_jpeg_resource_rgb_and_grey_become_colors),
        cmocka_unit_test(test_jpeg_resource_tiles_are_the_picture_of_the_library),
        cmocka_unit_test(test_jpeg_resource_rgb_picture_gives_grey_tiles),
        cmocka_unit_test(test_jpeg_resource_quantization_values_of_16_bits_are_read),
        cmocka_unit_test(test_jpeg_resource_view_scales_the_picture),
        cmocka_unit_test(test_jpeg_resource_view_enlarges_a_color_picture),
        cmocka_unit_test(test_jpeg_resource_tiles_below_the_picture_are_black),
        cmocka_unit_test(test_jpeg_resource_file_errors_are_reported),
        cmocka_unit_test(test_jpeg_resource_wrong_parameters_are_refused),
        cmocka_unit_test(test_jpeg_resource_wrong_size_is_refused),
        cmocka_unit_test(test_jpeg_resource_wrong_colors_are_refused),
        cmocka_unit_test(test_jpeg_resource_cut_file_is_refused),
        cmocka_unit_test(test_jpeg_resource_damaged_byte_does_no_harm),
        cmocka_unit_test(test_jpeg_resource_too_little_memory_is_reported),
    };

    return cmocka_run_group_tests_name("jpeg_resource", tests, group_setup, group_teardown);
}
