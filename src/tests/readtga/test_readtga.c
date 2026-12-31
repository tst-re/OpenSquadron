/**
 * @file test_readtga.c
 * @brief Tests of the TGA reader of the menu pictures with run-length packets, whole and damaged.
 *
 * The files and the services are made by the test. Every block of memory has a margin behind it that must not change,
 * so a write past the work bitmap shows.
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

#include "gsys/log.h"
#include "insane/bitmap.h"
#include "insane/memory.h"
#include "insane/stdfile.h"
#include "lecshare/types.h"
#include "readtga/readtga.h"

#define TEST_WIDTH 10
#define TEST_HEIGHT 4
#define TEST_PIXELS (TEST_WIDTH * TEST_HEIGHT)
#define TEST_MAX_FILE 4096
#define TEST_MARGIN 1024
#define TEST_MARGIN_VALUE 0xA5

#define TEST_TGA_COLOR 2
#define TEST_TGA_COLOR_RLE 10
#define TEST_TGA_TOP_LEFT 0x20
#define TEST_RUN 0x80

/* Result of readtga without a name in the code. */
#define TEST_NOT_OPENED (-103)

/* Services */

static uint8_t g_file[TEST_MAX_FILE];
static int g_size;
static int g_open_files;
static int g_blocks;
static const char *g_name = "picture.tga";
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

    /* The handle is the position: the reader has the file open twice while it looks for numbered files. */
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
        size = g_size - *at;
    }

    memcpy(buffer, g_file + *at, (size_t)size);
    *at += size;

    return size;
}

static int __cdecl test_Seek(void *handle, int offset, int origin)
{
    int *at = handle;

    *at = origin == 0 ? offset : *at + offset;

    return *at;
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

    return strcmp(name, "BITMAP.work") == 0 ? &bitmap_BitmapVtable_632AD0 : NULL;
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

    return readtga_Init_5374B0(&g_share, NULL) || readtga_Startup_537517() ? -1 : 0;
}

/* Files */

static void put(const void *bytes, int size)
{
    assert_true(g_size + size <= TEST_MAX_FILE);
    memcpy(g_file + g_size, bytes, (size_t)size);
    g_size += size;
}

static void start_file(int type, int width, int height, int pixel_size)
{
    struct tga_header header = {.imageType = (uint8_t)type,
                                .width = (uint16_t)width,
                                .height = (uint16_t)height,
                                .bitsPerPixel = (uint8_t)(8 * pixel_size),
                                .imageDescriptor = TEST_TGA_TOP_LEFT};

    g_size = 0;
    put(&header, sizeof(header));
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
    uint8_t packet = (uint8_t)(TEST_RUN | (count - 1));
    uint8_t pixel[4];

    make_pixel(pixel, value);
    put(&packet, 1);
    put(pixel, pixel_size);
}

static void put_literals(int value, int count, int pixel_size)
{
    uint8_t packet = (uint8_t)(count - 1);

    put(&packet, 1);

    for (int i = 0; i < count; ++i)
    {
        uint8_t pixel[4];

        make_pixel(pixel, value + i % 8);
        put(pixel, pixel_size);
    }
}

/* Calls */

static enum bitmap_pixel_format format_of(int pixel_size)
{
    static const enum bitmap_pixel_format formats[] = {BITMAP_FMT_PAL8, BITMAP_FMT_RGB555, BITMAP_FMT_RGB888,
                                                       BITMAP_FMT_ARGB8888};

    return formats[pixel_size - 1];
}

static struct insane_bitmap *decode(int pixel_size, int expected)
{
    struct insane_bitmap *bitmap = NULL;
    int blocks;

    g_log[0] = 0;
    assert_int_equal(bitmap_Create_50D2C7(&bitmap, TEST_WIDTH, TEST_HEIGHT, format_of(pixel_size)), 0);
    assert_non_null(bitmap);
    blocks = g_blocks;
    assert_int_equal(readtga_OpenAndGetFrame_538195(bitmap, NULL, (char *)g_name), expected);
    assert_int_equal(g_blocks, blocks);
    assert_int_equal(g_open_files, 0);

    return bitmap;
}

static void assert_pixel(const struct insane_bitmap *bitmap, int pixel_size, int index, int value)
{
    const uint8_t *at =
        (const uint8_t *)bitmap->pixels + index / TEST_WIDTH * bitmap->stride + index % TEST_WIDTH * pixel_size;
    uint8_t pixel[4];

    make_pixel(pixel, value);

    if (value == 0)
    {
        memset(pixel, 0, sizeof(pixel));
    }

    assert_memory_equal(at, pixel, (size_t)pixel_size);
}

/* Tests; the pixels have 1 to 4 bytes */

static void test_readtga_runs_and_literals_are_decoded(void **state)
{
    (void)state;

    for (int size = 1; size <= 4; ++size)
    {
        struct insane_bitmap *bitmap;

        start_file(TEST_TGA_COLOR_RLE, TEST_WIDTH, TEST_HEIGHT, size);
        put_run(1, 13, size);
        put_literals(2, 7, size);
        put_run(3, 20, size);
        bitmap = decode(size, 0);

        for (int i = 0; i < TEST_PIXELS; ++i)
        {
            assert_pixel(bitmap, size, i, i < 13 ? 1 : i < 20 ? 2 + i - 13 : 3);
        }

        bitmap_Free_50DAE8(&bitmap);
    }
}

static void test_readtga_too_long_packets_end_with_the_picture(void **state)
{
    (void)state;

    for (int size = 1; size <= 4; ++size)
    {
        for (int literal = 0; literal < 2; ++literal)
        {
            struct insane_bitmap *bitmap;

            start_file(TEST_TGA_COLOR_RLE, TEST_WIDTH, TEST_HEIGHT, size);
            put_run(1, TEST_PIXELS - 1, size);

            if (literal)
            {
                put_literals(2, 128, size);
            }
            else
            {
                put_run(2, 128, size);
            }

            put_run(3, 128, size);
            bitmap = decode(size, 0);

            for (int i = 0; i < TEST_PIXELS; ++i)
            {
                assert_pixel(bitmap, size, i, i < TEST_PIXELS - 1 ? 1 : 2);
            }

            bitmap_Free_50DAE8(&bitmap);
        }
    }
}

/* The file ends behind a packet, inside a pixel or inside the literals: the rest is black. */
static void test_readtga_cut_file_leaves_the_rest_black(void **state)
{
    (void)state;

    for (int size = 1; size <= 4; ++size)
    {
        int whole;

        start_file(TEST_TGA_COLOR_RLE, TEST_WIDTH, TEST_HEIGHT, size);
        put_run(1, 5, size);
        put_run(1, 5, size);
        put_literals(1, 1, size);
        whole = g_size;

        for (int cut = (int)sizeof(struct tga_header); cut <= whole; ++cut)
        {
            struct insane_bitmap *bitmap;
            int packets = (cut - (int)sizeof(struct tga_header)) / (1 + size);
            int pixels = packets < 3 ? 5 * packets : 11;

            g_size = cut;
            bitmap = decode(size, 0);

            for (int i = 0; i < TEST_PIXELS; ++i)
            {
                /* Of the last literal some bytes may be there. */
                if (i != pixels)
                {
                    assert_pixel(bitmap, size, i, i < pixels ? 1 : 0);
                }
            }

            bitmap_Free_50DAE8(&bitmap);
        }
    }
}

static void test_readtga_cut_plain_file_leaves_the_rest_black(void **state)
{
    struct insane_bitmap *bitmap;
    uint8_t pixel[4];

    (void)state;
    start_file(TEST_TGA_COLOR, TEST_WIDTH, TEST_HEIGHT, 3);
    make_pixel(pixel, 1);
    put(pixel, 3);
    bitmap = decode(3, 0);

    for (int i = 0; i < TEST_PIXELS; ++i)
    {
        assert_pixel(bitmap, 3, i, i < 1 ? 1 : 0);
    }

    bitmap_Free_50DAE8(&bitmap);
}

static void test_readtga_file_without_a_whole_header_is_refused(void **state)
{
    (void)state;
    start_file(TEST_TGA_COLOR, TEST_WIDTH, TEST_HEIGHT, 3);

    for (g_size = 0; g_size < (int)sizeof(struct tga_header); ++g_size)
    {
        struct insane_bitmap *bitmap = decode(3, READTGA_ERROR_PICTURE);

        assert_non_null(strstr(g_log, "\"picture.tga\""));
        bitmap_Free_50DAE8(&bitmap);
    }
}

/* 32768 x 32768 pixels of 4 bytes: the size of the bitmap would be 0 in an int. */
static void test_readtga_too_large_picture_is_refused(void **state)
{
    struct insane_bitmap *bitmap;

    (void)state;
    start_file(TEST_TGA_COLOR_RLE, 32768, 32768, 4);
    put_run(1, 128, 4);
    bitmap = decode(4, READTGA_ERROR_PICTURE);
    assert_non_null(strstr(g_log, "\"picture.tga\""));
    bitmap_Free_50DAE8(&bitmap);
}

/* The log of the game has the message once, although the file is read twice. Each file has a name of its own, because
 * the messages of all tests count. */
static void assert_logged_once(const char *name, int result, const char *reason)
{
    char expected[256];

    sprintf_s(expected, sizeof(expected), "[pictures] \"%s\": %s.\n", name, reason);
    g_name = name;
    g_game_log[0] = 0;

    for (int i = 0; i < 2; ++i)
    {
        struct insane_bitmap *bitmap = decode(3, result);

        bitmap_Free_50DAE8(&bitmap);
    }

    g_name = "picture.tga";
    assert_string_equal(g_game_log, expected);
}

static void test_readtga_damaged_files_are_in_the_log(void **state)
{
    static const char ends_early[] = "The file ends too early, the rest of the picture is black";

    (void)state;
    start_file(TEST_TGA_COLOR, TEST_WIDTH, TEST_HEIGHT, 3);
    g_size = 0;
    assert_logged_once("empty.tga", READTGA_ERROR_PICTURE, "The file is too short");
    g_size = (int)sizeof(struct tga_header) - 1;
    assert_logged_once("short.tga", READTGA_ERROR_PICTURE, "The file is too short");

    start_file(TEST_TGA_COLOR, READTGA_MAX_SIDE + 1, 1, 3);
    assert_logged_once("wide.tga", READTGA_ERROR_PICTURE, "The picture is too large");
    start_file(TEST_TGA_COLOR, 1, READTGA_MAX_SIDE + 1, 3);
    assert_logged_once("high.tga", READTGA_ERROR_PICTURE, "The picture is too large");

    /* The last byte is missing. */
    start_file(TEST_TGA_COLOR, TEST_WIDTH, TEST_HEIGHT, 3);
    memset(g_file + g_size, 1, TEST_PIXELS * 3 - 1);
    g_size += TEST_PIXELS * 3 - 1;
    assert_logged_once("cut.tga", 0, ends_early);

    start_file(TEST_TGA_COLOR_RLE, TEST_WIDTH, TEST_HEIGHT, 3);
    put_run(1, TEST_PIXELS - 1, 3);
    assert_logged_once("cut-packets.tga", 0, ends_early);
    put_run(1, 1, 3);
    --g_size;
    assert_logged_once("cut-run.tga", 0, ends_early);

    start_file(TEST_TGA_COLOR_RLE, TEST_WIDTH, TEST_HEIGHT, 3);
    put_literals(1, TEST_PIXELS, 3);
    --g_size;
    assert_logged_once("cut-literals.tga", 0, ends_early);

    /* The picture is drawn, so the menu has no error to show. */
    assert_string_equal(g_log, "");
}

static void test_readtga_good_and_missing_files_are_not_in_the_log(void **state)
{
    (void)state;
    g_name = "good.tga";
    g_game_log[0] = 0;

    for (int size = 1; size <= 4; ++size)
    {
        struct insane_bitmap *bitmap;

        start_file(TEST_TGA_COLOR, TEST_WIDTH, TEST_HEIGHT, size);
        memset(g_file + g_size, 1, (size_t)(TEST_PIXELS * size));
        g_size += TEST_PIXELS * size;
        bitmap = decode(size, 0);
        bitmap_Free_50DAE8(&bitmap);

        start_file(TEST_TGA_COLOR_RLE, TEST_WIDTH, TEST_HEIGHT, size);
        put_run(1, TEST_PIXELS / 2, size);
        put_literals(1, TEST_PIXELS / 2, size);
        bitmap = decode(size, 0);
        bitmap_Free_50DAE8(&bitmap);
    }

    g_name = "picture.tga";
    assert_int_equal(readtga_OpenAndGetFrame_538195(NULL, NULL, "missing.tga"), TEST_NOT_OPENED);
    assert_string_equal(g_log, "");
    assert_string_equal(g_game_log, "");
}

/* The menu makes a bitmap of this size before it asks for the picture. */
static void test_readtga_too_large_picture_is_not_opened(void **state)
{
    struct readtga_handle *handle = NULL;

    (void)state;
    start_file(TEST_TGA_COLOR, READTGA_MAX_SIDE + 1, 1, 3);
    assert_int_equal(readtga_Open_53770D(&handle, "picture.tga"), READTGA_ERROR_PICTURE);
    assert_null(handle);
    assert_int_equal(g_open_files, 0);

    /* The largest one opens. */
    start_file(TEST_TGA_COLOR, READTGA_MAX_SIDE, READTGA_MAX_SIDE, 3);
    assert_int_equal(readtga_Open_53770D(&handle, "picture.tga"), 0);
    readtga_Close_537855(&handle);
    assert_int_equal(g_open_files, 0);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_readtga_runs_and_literals_are_decoded),
        cmocka_unit_test(test_readtga_too_long_packets_end_with_the_picture),
        cmocka_unit_test(test_readtga_cut_file_leaves_the_rest_black),
        cmocka_unit_test(test_readtga_cut_plain_file_leaves_the_rest_black),
        cmocka_unit_test(test_readtga_file_without_a_whole_header_is_refused),
        cmocka_unit_test(test_readtga_too_large_picture_is_refused),
        cmocka_unit_test(test_readtga_damaged_files_are_in_the_log),
        cmocka_unit_test(test_readtga_good_and_missing_files_are_not_in_the_log),
        cmocka_unit_test(test_readtga_too_large_picture_is_not_opened),
    };

    return cmocka_run_group_tests(tests, group_setup, NULL);
}
