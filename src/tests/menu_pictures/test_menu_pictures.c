/**
 * @file test_menu_pictures.c
 * @brief Tests of the two callers that load a picture of the menu with a READANIM reader: sgfx (graphics) and pageres
 *        (font sheets), when the reader opens the file but cannot decode it.
 *
 * The reader is made by the test. The bitmaps and the image bank are those of the game.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdlib.h>
#include <string.h>

#include "imagebank/imagebank.h"
#include "insane/bitmap.h"
#include "insane/memory.h"
#include "insane/services.h"
#include "lecshare/types.h"
#include "pageres/pageres.h"
#include "sgfx/sgfx.h"

#define TEST_SIDE 16
#define TEST_SCREEN_WIDTH 640
#define TEST_SCREEN_HEIGHT 480

/* An error of a reader; the callers only pass it on. */
#define TEST_DECODE_ERROR (-108)

/* sgfx takes the time from the game, which this program does not link. No test needs it. */
int __cdecl game_GetTime_4EC133(void);

int __cdecl game_GetTime_4EC133(void)
{
    return 0;
}

/* Services */

static int g_blocks;
static int g_open_readers;
static int g_frame_result;
static const uint8_t *g_sheet; /* pixels of the frame, or NULL for the usual ones */
static enum bitmap_pixel_format g_format;

static void *__cdecl test_Alloc(int size, const char *file, int line)
{
    (void)file;
    (void)line;
    ++g_blocks;

    return malloc((size_t)size);
}

static void __cdecl test_Free(void *block, const char *file, int line)
{
    (void)file;
    (void)line;

    if (block)
    {
        --g_blocks;
    }

    free(block);
}

static struct memory_buffers_vtable g_memory = {.Alloc_55032D = test_Alloc, .Free_550477 = test_Free};

static int __cdecl test_OpenPicture(void **handle, char *filename)
{
    (void)filename;
    ++g_open_readers;
    *handle = &g_open_readers;

    return 0;
}

static void __cdecl test_ClosePicture(void **handle)
{
    --g_open_readers;
    *handle = NULL;
}

static int __cdecl test_GetFrameInfo(void *handle, int *width, int *height, int *duration, int *format, int *count)
{
    (void)handle;
    (void)duration;
    *width = TEST_SIDE;
    *height = TEST_SIDE;
    *format = g_format;

    if (count)
    {
        *count = 1;
    }

    return 0;
}

/* One frame of 8 x 8 pixels with the color 1 on the color 0, or an error. */
static int __cdecl test_GetFrame(void *handle, struct insane_bitmap *bitmap, hal_color_rgba *palette)
{
    (void)handle;

    if (g_frame_result == 0)
    {
        memset(palette, 0xFF, 1024);
        memset(bitmap->pixels, 0, (size_t)bitmap->stride * TEST_SIDE);

        for (int y = 1; y <= TEST_SIDE / 2; ++y)
        {
            memset((uint8_t *)bitmap->pixels + y * bitmap->stride + 1, 1, TEST_SIDE / 2);
        }

        if (g_sheet)
        {
            for (int i = 0; i < TEST_SIDE * TEST_SIDE; ++i)
            {
                memset((uint8_t *)bitmap->pixels + i * bitmap->bytesPerPixel, g_sheet[i] * 0x22,
                       (size_t)bitmap->bytesPerPixel);
            }
        }
    }

    return g_frame_result;
}

static struct insane_readanim_vtable g_reader = {
    .Open = test_OpenPicture, .Close = test_ClosePicture, .GetFrameInfo = test_GetFrameInfo, .GetFrame = test_GetFrame};

static int __cdecl test_GetBounds(int *width, int *height)
{
    *width = TEST_SCREEN_WIDTH;
    *height = TEST_SCREEN_HEIGHT;

    return 0;
}

static struct insane_bitmap *__cdecl test_GetInfo(void)
{
    static struct insane_bitmap screen = {.bytesPerPixel = 2};

    return &screen;
}

static struct rogueVideo_vtable g_video = {.GetBounds_4E7B79 = test_GetBounds, .GetInfo_4E7B9F = test_GetInfo};

static void *__cdecl test_GetService(const char *name, const char *config)
{
    (void)config;

    return strncmp(name, "MEMORY.", 7) == 0 ? &g_memory : NULL;
}

static int __cdecl test_Register(char *name, void *service)
{
    (void)name;
    (void)service;

    return 0;
}

static int test_Printf(const char *format, ...)
{
    (void)format;

    return 0;
}

static struct lec_share g_share = {
    .RegisterService_50BB16 = test_Register, .GetService_50BC78 = test_GetService, .Printf_50C66C = test_Printf};

static int group_setup(void **state)
{
    (void)state;

    if (bitmap_InitBitmapModule_50D1D0(&g_share, NULL) || bitmap_Startup_50D237())
    {
        return -1;
    }

    imagebank_BitmapService_6CF654 = &bitmap_BitmapVtable_632AD0;
    imagebank_MemoryService_6CF650 = &g_memory;
    insane_Bitmap_70860C = &bitmap_BitmapVtable_632AD0;
    insane_ImageBank_708620 = &imagebank_ImagebankVtable_639628;
    insane_Memory_708658 = &g_memory;
    insane_ReadAnim_708624 = &g_reader;
    insane_Video_70861C = &g_video;
    pageres_BitmapService_6B0F6C = &bitmap_BitmapVtable_632AD0;
    pageres_MemoryService_6B0F60 = &g_memory;
    pageres_ReadAnimService_6B0F74 = &g_reader;

    return 0;
}

static int test_setup(void **state)
{
    (void)state;
    g_blocks = 0;
    g_open_readers = 0;
    g_frame_result = 0;
    g_sheet = NULL;
    g_format = BITMAP_FMT_PAL8;

    return 0;
}

/* sgfx */

static struct sgfx_instance *g_graphic;

static int load_graphic(const char *name)
{
    return sgfx_LoadImage_5017BC(0, g_graphic, "", name, 1);
}

static int graphic_setup(void **state)
{
    g_graphic = calloc(1, sizeof(*g_graphic));

    return g_graphic ? test_setup(state) : -1;
}

static int graphic_teardown(void **state)
{
    (void)state;
    insane_ImageBank_708620->Close_55187C((struct imagebank_handle **)&g_graphic->imageBankHandle);
    free(g_graphic);

    return 0;
}

static void test_menu_pictures_graphic_is_loaded(void **state)
{
    (void)state;
    assert_int_equal(load_graphic("good.jpg"), 0);
    assert_int_not_equal(g_graphic->imageBankHandle, 0);
    assert_int_equal(g_graphic->base.rect.width, TEST_SIDE);
    assert_int_equal(g_open_readers, 0);
}

static void test_menu_pictures_undecoded_graphic_is_not_drawn(void **state)
{
    (void)state;
    g_frame_result = TEST_DECODE_ERROR;
    assert_int_equal(load_graphic("bad.jpg"), TEST_DECODE_ERROR);
    /* Without an image bank sgfx draws nothing. */
    assert_int_equal(g_graphic->imageBankHandle, 0);
    assert_int_equal(g_open_readers, 0);

    /* The file is read again the next time. */
    g_frame_result = 0;
    assert_int_equal(load_graphic("bad.jpg"), 0);
    assert_int_not_equal(g_graphic->imageBankHandle, 0);
}

/* pageres */

static void test_menu_pictures_sheet_is_loaded(void **state)
{
    void *sheet = NULL;

    (void)state;
    assert_int_equal(pageres_Open_50AC88(&sheet, "good.jpg"), 0);
    assert_non_null(sheet);
    assert_int_equal(((struct pageres_handle *)sheet)->frameCount, 1);
    pageres_Close_50B105(&sheet);
    assert_int_equal(g_open_readers, 0);
    assert_int_equal(g_blocks, 0);
}

static void test_menu_pictures_undecoded_sheet_is_refused(void **state)
{
    void *sheet = NULL;

    (void)state;
    g_frame_result = TEST_DECODE_ERROR;
    assert_int_equal(pageres_Open_50AC88(&sheet, "bad.jpg"), TEST_DECODE_ERROR);
    assert_null(sheet);
    assert_int_equal(g_open_readers, 0);
    assert_int_equal(g_blocks, 0);
}

/* Opens the sheet and returns its number of frames; every frame lies inside of it. */
static int count_frames(const uint8_t *pixels)
{
    struct pageres_handle *page;
    void *sheet = NULL;
    int count;

    g_sheet = pixels;
    assert_int_equal(pageres_Open_50AC88(&sheet, "sheet.bm"), 0);
    page = sheet;
    count = page->frameCount;

    for (int i = 0; i < count; ++i)
    {
        const struct rect_xywh *frame = &page->frameEntries[i];

        assert_in_range(frame->x, 1, TEST_SIDE - 1);
        assert_in_range(frame->y, 1, TEST_SIDE - 1);
        assert_in_range(frame->width, 1, TEST_SIDE - frame->x);
        assert_in_range(frame->height, 1, TEST_SIDE - frame->y);
    }

    pageres_Close_50B105(&sheet);
    assert_int_equal(g_blocks, 0);

    return count;
}

static void test_menu_pictures_frames_of_a_sheet_are_found(void **state)
{
    static const enum bitmap_pixel_format formats[] = {BITMAP_FMT_PAL8,    BITMAP_FMT_RGB555,   BITMAP_FMT_RGB565,
                                                       BITMAP_FMT_BGR565,  BITMAP_FMT_ARGB1555, BITMAP_FMT_RGB888,
                                                       BITMAP_FMT_ARGB8888};

    uint8_t pixels[TEST_SIDE * TEST_SIDE];

    (void)state;
    memset(pixels, 2, sizeof(pixels));

    /* Lines of the color 1 around two rows of three frames of 3 x 4 pixels, two lines between the rows. What is right of
     * the last line is no line. */
    for (int y = 0; y <= 11; ++y)
    {
        for (int x = 0; x <= 12; ++x)
        {
            pixels[y * TEST_SIDE + x] = (uint8_t)(x % 4 == 0 || y % 6 == 0 || y % 6 == 5);
        }
    }

    for (size_t i = 0; i < sizeof(formats) / sizeof(formats[0]); ++i)
    {
        g_format = formats[i];
        assert_int_equal(count_frames(pixels), 6);
    }
}

static void test_menu_pictures_sheet_without_lines_ends(void **state)
{
    uint8_t pixels[TEST_SIDE * TEST_SIDE];
    uint32_t random = 1;

    (void)state;

    /* The left side is a line above and none below: the original finds the same frame again and again. */
    memset(pixels, 0, sizeof(pixels));
    memset(pixels + 2 * TEST_SIDE, 1, sizeof(pixels) - 2 * TEST_SIDE);
    memset(pixels + TEST_SIDE + 1, 1, TEST_SIDE - 1);
    (void)count_frames(pixels);

    for (int i = 0; i < 2000; ++i)
    {
        for (size_t at = 0; at < sizeof(pixels); ++at)
        {
            random = random * 1664525 + 1013904223;
            pixels[at] = (uint8_t)(random >> 31);
        }

        assert_in_range(count_frames(pixels), 0, sizeof(pixels));
    }
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup_teardown(test_menu_pictures_graphic_is_loaded, graphic_setup, graphic_teardown),
        cmocka_unit_test_setup_teardown(test_menu_pictures_undecoded_graphic_is_not_drawn, graphic_setup,
                                        graphic_teardown),
        cmocka_unit_test_setup(test_menu_pictures_sheet_is_loaded, test_setup),
        cmocka_unit_test_setup(test_menu_pictures_undecoded_sheet_is_refused, test_setup),
        cmocka_unit_test_setup(test_menu_pictures_frames_of_a_sheet_are_found, test_setup),
        cmocka_unit_test_setup(test_menu_pictures_sheet_without_lines_ends, test_setup),
    };

    return cmocka_run_group_tests(tests, group_setup, NULL);
}
