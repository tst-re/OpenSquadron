/**
 * @file test_readbm.c
 * @brief Tests of the BM reader of the fonts of the menu, with whole and damaged files.
 *
 * The files and the services are made by the test. Every block of memory has a margin behind it that must not change,
 * so a write past the work bitmap shows.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gsys/log.h"
#include "hal/types.h"
#include "insane/bitmap.h"
#include "insane/memory.h"
#include "insane/stdfile.h"
#include "lecshare/types.h"
#include "readbm/readbm.h"

#define TEST_WIDTH 10
#define TEST_HEIGHT 4
#define TEST_PIXELS (TEST_WIDTH * TEST_HEIGHT)
#define TEST_MAX_FILE 8192
#define TEST_MARGIN 1024
#define TEST_MARGIN_VALUE 0xA5

#define TEST_HEADER_SIZE 128
#define TEST_RUN 1

/* Results of readbm without a name in the code. */
#define TEST_NO_FRAME (-1)
#define TEST_WRONG_MAGIC (-102)
#define TEST_NOT_OPENED (-103)

/* Services */

static uint8_t g_file[TEST_MAX_FILE];
static int g_size;
static int g_open_files;
static int g_blocks;
static const char *g_name = "picture.bm";
static char g_log[1024];      /* last message of the INSANE library */
static char g_game_log[2048]; /* everything in the log of the game */

struct test_block
{
    size_t size;
    uint8_t data[1];
};

static void *__cdecl test_Alloc(int size, const char *file, int line)
{
    struct test_block *block = malloc(sizeof(*block) + (size_t)size + TEST_MARGIN);

    (void)file;
    (void)line;
    assert_non_null(block);
    block->size = (size_t)size;
    memset(block->data, TEST_MARGIN_VALUE, (size_t)size + TEST_MARGIN);
    ++g_blocks;

    return block->data;
}

static void __cdecl test_Free(void *data, const char *file, int line)
{
    struct test_block *block;

    (void)file;
    (void)line;

    if (!data)
    {
        return;
    }

    block = (struct test_block *)((uint8_t *)data - offsetof(struct test_block, data));

    for (int i = 0; i < TEST_MARGIN; ++i)
    {
        assert_int_equal(block->data[block->size + i], TEST_MARGIN_VALUE);
    }

    --g_blocks;
    free(block);
}

static void *__cdecl test_Open(const char *path, const char *mode)
{
    int *at;

    (void)mode;

    if (strcmp(path, g_name) != 0)
    {
        return NULL;
    }

    /* The handle is the position. */
    at = calloc(1, sizeof(*at));
    assert_non_null(at);
    ++g_open_files;

    return at;
}

static int __cdecl test_Close(void *handle)
{
    free(handle);
    --g_open_files;

    return 0;
}

static int __cdecl test_Read(void *handle, void *buffer, int size)
{
    int *at = handle;

    if (size > g_size - *at)
    {
        size = *at < g_size ? g_size - *at : 0;
    }

    memcpy(buffer, g_file + *at, (size_t)size);
    *at += size;

    return size;
}

static int __cdecl test_Seek(void *handle, int offset, int origin)
{
    int *at = handle;

    int target = offset + (origin == SEEK_SET ? 0 : origin == SEEK_CUR ? *at : g_size);

    /* As fseek: a position in front of the file is an error, and nothing moves. */
    if (target < 0)
    {
        return -1;
    }

    *at = target;

    return 0;
}

static int __cdecl test_Tell(void *handle)
{
    return *(int *)handle;
}

static int __cdecl test_GetChar(void *handle)
{
    int *at = handle;

    return *at < g_size ? g_file[(*at)++] : -1;
}

static int test_Printf(const char *format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    vsnprintf(g_log, sizeof(g_log), format, arguments);
    va_end(arguments);

    return 0;
}

static void test_Sink(const char *text)
{
    strcat_s(g_game_log, sizeof(g_game_log), text);
}

static struct memory_buffers_vtable g_memory = {.Alloc_55032D = test_Alloc, .Free_550477 = test_Free};
static struct stdfile_file_vtable g_file_service = {.Open_51D360 = test_Open,
                                                    .Close_51D378 = test_Close,
                                                    .Read_51D38D = test_Read,
                                                    .Seek_51D3DA = test_Seek,
                                                    .Tell_51D3C5 = test_Tell,
                                                    .GetChar_51D56D = test_GetChar};

static void *__cdecl test_GetService(const char *name, const char *config)
{
    (void)config;

    if (strcmp(name, "MEMORY.workspace") == 0)
    {
        return &g_memory;
    }

    if (strcmp(name, "FILE.io") == 0)
    {
        return &g_file_service;
    }

    return strcmp(name, "BITMAP.workspace") == 0 ? &bitmap_BitmapVtable_632AD0 : NULL;
}

static int __cdecl test_Register(char *name, void *service)
{
    (void)name;
    (void)service;

    return 0;
}

static struct lec_share g_share = {
    .RegisterService_50BB16 = test_Register, .GetService_50BC78 = test_GetService, .Printf_50C66C = test_Printf};

static int group_setup(void **state)
{
    (void)state;
    gsys_SetLogSink(test_Sink);

    if (bitmap_InitBitmapModule_50D1D0(&g_share, NULL) || bitmap_Startup_50D237())
    {
        return -1;
    }

    return readbm_Init_5381F0(&g_share, NULL) || readbm_Startup_538257() ? -1 : 0;
}

/* Files */

static void put(const void *bytes, int size)
{
    assert_true(g_size + size <= TEST_MAX_FILE);
    memcpy(g_file + g_size, bytes, (size_t)size);
    g_size += size;
}

static void put_u32(uint32_t value)
{
    uint8_t bytes[4] = {(uint8_t)value, (uint8_t)(value >> 8), (uint8_t)(value >> 16), (uint8_t)(value >> 24)};

    put(bytes, sizeof(bytes));
}

static void set_u32(int offset, uint32_t value)
{
    int size = g_size;

    g_size = offset;
    put_u32(value);
    g_size = size;
}

static enum bitmap_pixel_format format_of(int pixel_size)
{
    static const enum bitmap_pixel_format formats[] = {BITMAP_FMT_PAL8, BITMAP_FMT_RGB565, BITMAP_FMT_RGB888,
                                                       BITMAP_FMT_ARGB8888};

    return formats[pixel_size - 1];
}

static void put_size(int width, int height)
{
    put_u32((uint32_t)width);
    put_u32((uint32_t)height);
}

/* Header of a file with one frame and the size of that frame. The channels are those of format_of. */
static void start_file(int pixel_size, enum readbm_compression compression, int palette_type)
{
    static const uint32_t channels[5][12] = {
        [2] = {5, 6, 5, 11, 5, 0, 3, 2, 3}, [3] = {8, 8, 8, 16, 8, 0}, [4] = {8, 8, 8, 16, 8, 0, 0, 0, 0, 8, 24, 0}};
    static const uint8_t reserved[40] = {0};

    g_size = 0;
    put("BM  ", 4);
    put_u32(10);
    put_u32((uint32_t)compression);
    put_u32((uint32_t)palette_type);
    put_u32(1); /* frames */
    put_u32(0);
    put_u32(0);
    put_u32(0);
    put_u32(pixel_size == 1 ? 0 : pixel_size == 4 ? 2 : 1); /* color model */
    put_u32(8 * (uint32_t)pixel_size);

    for (int i = 0; i < 12; ++i)
    {
        put_u32(channels[pixel_size][i]);
    }

    put(reserved, sizeof(reserved));
    assert_int_equal(g_size, TEST_HEADER_SIZE);
    put_size(TEST_WIDTH, TEST_HEIGHT);
}

/* A pixel whose bytes are all different. */
static void make_pixel(uint8_t pixel[4], int value)
{
    for (int i = 0; i < 4; ++i)
    {
        pixel[i] = (uint8_t)(value + 16 * i);
    }
}

static void put_run(int value, int count, int pixel_size)
{
    uint8_t packet = (uint8_t)((count - 1) * 2 | TEST_RUN);
    uint8_t pixel[4];

    make_pixel(pixel, value);
    put(&packet, 1);
    put(pixel, pixel_size);
}

static void put_literals(int value, int count, int pixel_size)
{
    uint8_t packet = (uint8_t)((count - 1) * 2);

    put(&packet, 1);

    for (int i = 0; i < count; ++i)
    {
        uint8_t pixel[4];

        make_pixel(pixel, value + i % 8);
        put(pixel, pixel_size);
    }
}

/* The pixels of a whole picture: 13 times 1, then 2 to 8, then 20 times 3. */
static int pixel_value(int index)
{
    return index < 13 ? 1 : index < 20 ? 2 + index - 13 : 3;
}

static void put_picture(int pixel_size, enum readbm_compression compression)
{
    if (compression == READBM_COMPRESSION_NONE)
    {
        for (int i = 0; i < TEST_PIXELS; ++i)
        {
            uint8_t pixel[4];

            make_pixel(pixel, pixel_value(i));
            put(pixel, pixel_size);
        }

        return;
    }

    put_u32(12345); /* size of the packets; the reader does not use it */
    put_run(1, 13, pixel_size);
    put_literals(2, 7, pixel_size);
    put_run(3, 20, pixel_size);
}

/* Color i is (i, i + 1, i + 2), in a palette with alpha also i + 3. */
static void put_palette(int entry_size)
{
    for (int i = 0; i < 256; ++i)
    {
        uint8_t color[4] = {(uint8_t)i, (uint8_t)(i + 1), (uint8_t)(i + 2), (uint8_t)(i + 3)};

        put(color, entry_size);
    }
}

static void make_file(int pixel_size, enum readbm_compression compression)
{
    start_file(pixel_size, compression, READBM_PALETTE_RGBA);
    put_picture(pixel_size, compression);
    put_palette(4);
}

/* Calls */

static struct insane_bitmap *make_bitmap(enum bitmap_pixel_format format)
{
    struct insane_bitmap *bitmap = NULL;

    assert_int_equal(bitmap_Create_50D2C7(&bitmap, TEST_WIDTH, TEST_HEIGHT, format), 0);
    assert_non_null(bitmap);

    return bitmap;
}

/* Reads the file into the bitmap. Whatever the result, the reader keeps no memory and no open file. */
static void read_file(struct insane_bitmap *bitmap, struct hal_color_rgba *palette, int expected)
{
    int blocks = g_blocks;

    g_log[0] = 0;
    assert_int_equal(readbm_OpenAndGetFrame_539294(bitmap, palette, (char *)g_name), expected);
    assert_int_equal(g_blocks, blocks);
    assert_int_equal(g_open_files, 0);
}

static void assert_picture(const struct insane_bitmap *bitmap, int pixel_size)
{
    for (int i = 0; i < TEST_PIXELS; ++i)
    {
        const uint8_t *at =
            (const uint8_t *)bitmap->pixels + i / TEST_WIDTH * bitmap->stride + i % TEST_WIDTH * pixel_size;
        uint8_t pixel[4];

        make_pixel(pixel, pixel_value(i));
        assert_memory_equal(at, pixel, (size_t)pixel_size);
    }
}

/* Whole files; the pixels have 1 to 4 bytes */

static void test_readbm_pixels_are_decoded(void **state)
{
    (void)state;

    for (int compression = READBM_COMPRESSION_NONE; compression <= READBM_COMPRESSION_RLE_2; ++compression)
    {
        for (int size = 1; size <= 4; ++size)
        {
            struct insane_bitmap *bitmap = make_bitmap(format_of(size));
            struct hal_color_rgba palette[256];

            make_file(size, compression);
            read_file(bitmap, palette, 0);
            assert_picture(bitmap, size);
            assert_string_equal(g_log, "");
            bitmap_Free_50DAE8(&bitmap);
        }
    }
}

static void test_readbm_pixels_are_converted_for_the_caller(void **state)
{
    static const uint16_t pixels[4] = {0x0000, 0xFFFF, 0x0841, 0xF800};
    static const uint8_t expected[4][4] = {
        {7, 3, 7, 0xFF}, {0xFF, 0xFF, 0xFF, 0xFF}, {15, 11, 15, 0xFF}, {0xFF, 3, 7, 0xFF}};
    struct insane_bitmap *bitmap = NULL;

    (void)state;
    /* R, G, B, A in the order of the bytes, so the pixels are not converted a second time. */
    start_file(2, READBM_COMPRESSION_NONE, 0);
    set_u32(0x80, 4);
    set_u32(0x84, 1);
    put(pixels, sizeof(pixels));
    assert_int_equal(bitmap_Create_50D2C7(&bitmap, 4, 1, BITMAP_FMT_ARGB8888), 0);
    bitmap->rShift = 0;
    bitmap->bShift = 16;
    read_file(bitmap, NULL, 0);
    assert_memory_equal(bitmap->pixels, expected, sizeof(expected));
    bitmap_Free_50DAE8(&bitmap);
}

static void test_readbm_palettes_are_read(void **state)
{
    (void)state;

    for (int entry_size = 3; entry_size <= 4; ++entry_size)
    {
        struct insane_bitmap *bitmap = make_bitmap(BITMAP_FMT_PAL8);
        struct hal_color_rgba palette[256];

        start_file(1, READBM_COMPRESSION_RLE, entry_size == 3 ? READBM_PALETTE_RGB : READBM_PALETTE_RGBA);
        put_picture(1, READBM_COMPRESSION_RLE);
        put_palette(entry_size);
        read_file(bitmap, palette, 0);
        assert_picture(bitmap, 1);

        for (int i = 0; i < 256; ++i)
        {
            assert_int_equal(palette[i].r, i);
            assert_int_equal(palette[i].g, (i + 1) & 0xFF);
            assert_int_equal(palette[i].b, (i + 2) & 0xFF);
            assert_int_equal(palette[i].a, entry_size == 3 ? 0xFF : (i + 3) & 0xFF);
        }

        bitmap_Free_50DAE8(&bitmap);
    }
}

static void test_readbm_palette_is_read_without_the_pixels(void **state)
{
    struct hal_color_rgba palette[256];

    (void)state;
    make_file(1, READBM_COMPRESSION_RLE);
    read_file(NULL, palette, 0);
    assert_int_equal(palette[7].g, 8);
}

static void test_readbm_frames_follow_each_other(void **state)
{
    struct insane_bitmap *bitmap = make_bitmap(BITMAP_FMT_PAL8);
    struct readbm_handle *handle = NULL;
    struct hal_color_rgba palette[256];
    int width = 0;
    int height = 0;
    int count = 0;

    (void)state;
    start_file(1, READBM_COMPRESSION_RLE, READBM_PALETTE_RGBA);
    set_u32(0x10, 2);
    put_picture(1, READBM_COMPRESSION_RLE);
    put_size(5, 2);
    put_u32(0);
    put_run(9, 10, 1);
    put_palette(4);

    assert_int_equal(readbm_Open_5384DF(&handle, (char *)g_name), 0);
    assert_int_equal(readbm_GetFrame_538902(handle, bitmap, palette), 0);
    assert_picture(bitmap, 1);
    assert_int_equal(readbm_GetFrame_538902(handle, bitmap, palette), 0);
    assert_int_equal(readbm_GetFrameInfo_538790(handle, &width, &height, NULL, NULL, &count), 0);
    assert_int_equal(width, 5);
    assert_int_equal(height, 2);
    assert_int_equal(count, 2);
    assert_int_equal(((uint8_t *)bitmap->pixels)[0], 9);
    assert_int_equal(((uint8_t *)bitmap->pixels)[4], 9);
    assert_int_equal(((uint8_t *)bitmap->pixels)[5], 1);
    assert_int_equal(palette[1].b, 3);

    /* What follows the last frame is the palette, no frame. */
    assert_int_equal(readbm_GetFrame_538902(handle, bitmap, palette), TEST_NO_FRAME);
    readbm_Close_538724(&handle);
    assert_null(handle);
    bitmap_Free_50DAE8(&bitmap);
    assert_int_equal(g_open_files, 0);
}

static void test_readbm_format_for_the_caller(void **state)
{
    static const struct
    {
        uint32_t model;
        uint32_t bits;
        uint32_t blue_loss;
        int format;
    } cases[] = {{0, 8, 0, BITMAP_FMT_PAL8},      {1, 15, 0, BITMAP_FMT_RGB555},   {1, 15, 3, BITMAP_FMT_BGR555},
                 {1, 16, 0, BITMAP_FMT_RGB565},   {1, 16, 3, BITMAP_FMT_BGR565},   {1, 24, 0, BITMAP_FMT_RGB888},
                 {1, 24, 1, BITMAP_FMT_BGR888},   {2, 16, 0, BITMAP_FMT_ARGB1555}, {2, 16, 3, BITMAP_FMT_ABGR1555},
                 {2, 32, 0, BITMAP_FMT_ARGB8888}, {2, 32, 1, BITMAP_FMT_ABGR8888}};

    (void)state;

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        struct readbm_handle *handle = NULL;
        int format = -1;
        int duration = 0;

        make_file(4, READBM_COMPRESSION_NONE);
        set_u32(0x20, cases[i].model);
        set_u32(0x24, cases[i].bits);
        set_u32(0x48, cases[i].blue_loss);
        assert_int_equal(readbm_Open_5384DF(&handle, (char *)g_name), 0);
        assert_int_equal(readbm_GetFrameInfo_538790(handle, NULL, NULL, &duration, &format, NULL), 0);
        assert_int_equal(format, cases[i].format);
        assert_int_equal(duration, 100000);
        readbm_Close_538724(&handle);
    }

    assert_int_not_equal(readbm_GetFrameInfo_538790(NULL, NULL, NULL, NULL, NULL, NULL), 0);
}

static void test_readbm_files_are_recognized(void **state)
{
    (void)state;
    make_file(1, READBM_COMPRESSION_RLE);
    assert_int_equal(readbm_CanRead_53840B("other.BM", 0), 1);
    assert_int_equal(readbm_CanRead_53840B("other.tga", 1), 0);
    g_name = "picture.dat";
    assert_int_equal(readbm_CanRead_53840B((char *)g_name, 0), 0);
    assert_int_equal(readbm_CanRead_53840B((char *)g_name, 1), 1);
    g_size = 3;
    assert_int_equal(readbm_CanRead_53840B((char *)g_name, 1), 0);
    g_name = "picture.bm";
    assert_int_equal(g_open_files, 0);
}

/* Damaged files */

static void test_readbm_too_long_packets_end_with_the_picture(void **state)
{
    (void)state;

    for (int size = 1; size <= 4; ++size)
    {
        for (int is_run = 0; is_run <= 1; ++is_run)
        {
            struct insane_bitmap *bitmap = make_bitmap(format_of(size));
            uint8_t pixel[4];

            start_file(size, READBM_COMPRESSION_RLE, 0);
            put_u32(0);
            put_run(1, TEST_PIXELS - 1, size);

            if (is_run)
            {
                put_run(4, 128, size);
            }
            else
            {
                put_literals(4, 128, size);
            }

            /* The margin behind the work bitmap is checked when it is freed. */
            read_file(bitmap, NULL, 0);
            make_pixel(pixel, 4);
            assert_memory_equal((uint8_t *)bitmap->pixels + (TEST_PIXELS - 1) * size, pixel, (size_t)size);
            bitmap_Free_50DAE8(&bitmap);
        }
    }
}

static void test_readbm_packets_have_the_pixel_size_of_the_file(void **state)
{
    struct insane_bitmap *bitmap = make_bitmap(BITMAP_FMT_ARGB8888);

    (void)state;
    make_file(3, READBM_COMPRESSION_RLE);
    read_file(bitmap, NULL, 0);

    for (int i = 0; i < TEST_PIXELS; ++i)
    {
        uint8_t pixel[4];

        make_pixel(pixel, pixel_value(i));
        pixel[3] = 0xFF;
        assert_memory_equal((uint8_t *)bitmap->pixels + 4 * i, pixel, 4);
    }

    bitmap_Free_50DAE8(&bitmap);
}

static void test_readbm_palette_of_a_cut_file_is_refused(void **state)
{
    struct hal_color_rgba palette[256];

    (void)state;
    make_file(1, READBM_COMPRESSION_NONE);
    g_size = TEST_HEADER_SIZE + 8 + 1023;
    read_file(NULL, palette, READBM_ERROR_PICTURE);
}

static void test_readbm_cut_file_is_refused(void **state)
{
    (void)state;

    for (int compression = READBM_COMPRESSION_NONE; compression <= READBM_COMPRESSION_RLE; ++compression)
    {
        for (int size = 1; size <= 4; ++size)
        {
            struct insane_bitmap *bitmap = make_bitmap(format_of(size));
            int whole;

            make_file(size, compression);
            whole = g_size;

            for (g_size = 0; g_size < whole; ++g_size)
            {
                struct hal_color_rgba palette[256];

                read_file(bitmap, palette, READBM_ERROR_PICTURE);
                assert_non_null(
                    strstr(g_log, g_size < TEST_HEADER_SIZE + 8 ? "The file is too short" : "The file ends too early"));
            }

            bitmap_Free_50DAE8(&bitmap);
        }
    }
}

static void test_readbm_wrong_header_is_refused(void **state)
{
    static const struct
    {
        int pixel_size;
        int offset;
        uint32_t value;
        const char *reason;
    } cases[] = {{1, 0x08, 3, "compression"},
                 {1, 0x08, UINT32_MAX, "compression"},
                 {1, 0x10, 0, "number of frames"},
                 {1, 0x10, READBM_MAX_FRAMES + 1, "number of frames"},
                 {1, 0x20, 1, "color"},
                 {1, 0x20, 2, "color"},
                 {1, 0x24, 9, "color"},
                 {1, 0x24, 32, "color"},
                 {4, 0x20, 0, "color"},
                 {4, 0x20, 3, "color"},
                 {4, 0x20, 4, "color"},
                 {4, 0x20, 5, "color"},
                 {4, 0x24, 8, "color"},
                 {4, 0x24, 33, "color"},
                 {4, 0x24, UINT32_MAX, "color"},
                 {4, 0x28, 9, "color"},
                 {4, 0x2C, UINT32_MAX, "color"},
                 {4, 0x30, 1000000, "color"},
                 {4, 0x34, 32, "color"},
                 {4, 0x40, 9, "color"},
                 {4, 0x4C, 9, "color"},
                 {1, 0x80, 0, "no pixels"},
                 {1, 0x84, 0, "no pixels"},
                 {1, 0x80, READBM_MAX_SIDE + 1, "too large"},
                 {1, 0x84, UINT32_MAX, "too large"}};

    (void)state;

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        struct readbm_handle *handle = NULL;

        make_file(cases[i].pixel_size, READBM_COMPRESSION_RLE);
        set_u32(cases[i].offset, cases[i].value);
        g_log[0] = 0;
        assert_int_equal(readbm_Open_5384DF(&handle, (char *)g_name), READBM_ERROR_PICTURE);
        assert_null(handle);
        assert_non_null(strstr(g_log, cases[i].reason));
        assert_int_equal(g_open_files, 0);
        assert_int_equal(g_blocks, 0);
    }
}

static void test_readbm_wrong_size_of_a_later_frame_is_refused(void **state)
{
    static const int sizes[][2] = {{0, 4}, {4, 0}, {READBM_MAX_SIDE + 1, 4}, {INT_MAX, INT_MAX}};

    (void)state;

    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i)
    {
        struct insane_bitmap *bitmap = make_bitmap(BITMAP_FMT_PAL8);
        struct readbm_handle *handle = NULL;

        start_file(1, READBM_COMPRESSION_NONE, 0);
        set_u32(0x10, 2);
        put_picture(1, READBM_COMPRESSION_NONE);
        put_size(sizes[i][0], sizes[i][1]);
        put_palette(4);
        assert_int_equal(readbm_Open_5384DF(&handle, (char *)g_name), 0);
        assert_int_equal(readbm_GetFrame_538902(handle, bitmap, NULL), 0);
        assert_int_equal(readbm_GetFrame_538902(handle, bitmap, NULL), READBM_ERROR_PICTURE);
        assert_picture(bitmap, 1);
        readbm_Close_538724(&handle);
        bitmap_Free_50DAE8(&bitmap);
    }
}

static void test_readbm_file_of_another_format_is_refused(void **state)
{
    (void)state;
    make_file(1, READBM_COMPRESSION_RLE);
    g_file[2] = '6';
    read_file(NULL, NULL, TEST_WRONG_MAGIC);
    assert_non_null(strstr(g_log, "Not a BM file"));
}

static void test_readbm_missing_palette_is_black(void **state)
{
    struct insane_bitmap *bitmap = make_bitmap(BITMAP_FMT_PAL8);
    struct hal_color_rgba palette[256];

    (void)state;
    memset(palette, 0x5A, sizeof(palette));
    start_file(1, READBM_COMPRESSION_RLE, 0);
    put_picture(1, READBM_COMPRESSION_RLE);
    g_game_log[0] = 0;
    g_name = "no-palette.bm";
    read_file(bitmap, palette, 0);
    g_name = "picture.bm";
    assert_picture(bitmap, 1);

    for (int i = 0; i < 256; ++i)
    {
        assert_memory_equal(&palette[i], "\0\0\0\xFF", 4);
    }

    assert_string_equal(g_game_log, "[pictures] \"no-palette.bm\": The picture has no palette, it is black.\n");
    bitmap_Free_50DAE8(&bitmap);
}

/* The log of the game */

static void test_readbm_damaged_file_is_named_once(void **state)
{
    (void)state;
    make_file(1, READBM_COMPRESSION_RLE);
    g_size = 200;
    g_game_log[0] = 0;
    g_name = "damaged.bm";

    for (int i = 0; i < 3; ++i)
    {
        struct insane_bitmap *bitmap = make_bitmap(BITMAP_FMT_PAL8);

        read_file(bitmap, (struct hal_color_rgba[256]){0}, READBM_ERROR_PICTURE);
        bitmap_Free_50DAE8(&bitmap);
    }

    g_name = "picture.bm";
    assert_string_equal(g_game_log, "[pictures] \"damaged.bm\": The file ends too early.\n");
}

static void test_readbm_good_and_missing_files_are_not_in_the_log(void **state)
{
    struct insane_bitmap *bitmap = make_bitmap(BITMAP_FMT_PAL8);
    struct hal_color_rgba palette[256];

    (void)state;
    g_game_log[0] = 0;
    g_name = "good.bm";
    make_file(1, READBM_COMPRESSION_RLE);
    read_file(bitmap, palette, 0);
    g_name = "picture.bm";
    assert_int_equal(readbm_OpenAndGetFrame_539294(bitmap, palette, "missing.bm"), TEST_NOT_OPENED);
    assert_string_equal(g_game_log, "");
    bitmap_Free_50DAE8(&bitmap);
    assert_int_equal(g_blocks, 0);
}

static void test_readbm_long_path_is_cut_in_the_log(void **state)
{
    char path[2 * READBM_MAX_PATH];

    (void)state;
    memset(path, 'x', sizeof(path));
    memcpy(path + sizeof(path) - 4, ".bm", 4);
    make_file(1, READBM_COMPRESSION_RLE);
    g_size = 10;
    g_name = path;
    g_game_log[0] = 0;
    read_file(NULL, NULL, READBM_ERROR_PICTURE);
    g_name = "picture.bm";
    assert_non_null(strstr(g_game_log, "xxx\": The file is too short."));
    assert_true(strlen(g_game_log) < READBM_MAX_PATH + 50);
    assert_int_equal(g_blocks, 0);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_readbm_pixels_are_decoded),
        cmocka_unit_test(test_readbm_pixels_are_converted_for_the_caller),
        cmocka_unit_test(test_readbm_palettes_are_read),
        cmocka_unit_test(test_readbm_palette_is_read_without_the_pixels),
        cmocka_unit_test(test_readbm_frames_follow_each_other),
        cmocka_unit_test(test_readbm_format_for_the_caller),
        cmocka_unit_test(test_readbm_files_are_recognized),
        cmocka_unit_test(test_readbm_too_long_packets_end_with_the_picture),
        cmocka_unit_test(test_readbm_packets_have_the_pixel_size_of_the_file),
        cmocka_unit_test(test_readbm_palette_of_a_cut_file_is_refused),
        cmocka_unit_test(test_readbm_cut_file_is_refused),
        cmocka_unit_test(test_readbm_wrong_header_is_refused),
        cmocka_unit_test(test_readbm_wrong_size_of_a_later_frame_is_refused),
        cmocka_unit_test(test_readbm_file_of_another_format_is_refused),
        cmocka_unit_test(test_readbm_missing_palette_is_black),
        cmocka_unit_test(test_readbm_damaged_file_is_named_once),
        cmocka_unit_test(test_readbm_good_and_missing_files_are_not_in_the_log),
        cmocka_unit_test(test_readbm_long_path_is_cut_in_the_log),
    };

    return cmocka_run_group_tests(tests, group_setup, NULL);
}
