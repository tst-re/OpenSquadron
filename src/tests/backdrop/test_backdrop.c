/**
 * @file test_backdrop.c
 * @brief Tests of the backgrounds made of JPEG pictures of DATA.DAT: tiles, pictures of another size, damaged pictures.
 *
 * The materials are those of the test: it keeps the first pixel of each texture.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdbool.h>
#include <string.h>

#include "gsys_test_abort.h"
#include "gsys_test_session.h"
#include "jpeg_test_file.h"

#include "backdrop/backdrop.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "hal/debug_font.h"
#include "hal/material.h"
#include "hal/surface.h"
#include "layers/layers.h"

#define TEST_MAX_MATERIALS 64
#define TEST_TILE_WIDTH 64
#define TEST_TILE_HEIGHT 32
#define TEST_FORMAT_RGB555 2
#define TEST_FLAG_ALPHA 4

/* Formats of the textures: 3 bytes for a pixel, and 4 with alpha. */
#define TEST_TEXTURE_RGB 3
#define TEST_TEXTURE_RGBA 0x8003

/* The frame for the portrait of a pilot. */
#define TEST_FRAME_WIDTH 192
#define TEST_FRAME_HEIGHT 160
#define TEST_FRAME_TILES 15

extern int game_DataResourceId_7051F0;

static struct test_gsys_archive g_archive;
static struct test_gsys_package g_package;
static int g_materials;
static int g_updates;
static uint16_t g_format[TEST_MAX_MATERIALS];
static uint8_t g_pixels[TEST_MAX_MATERIALS][TEST_TILE_WIDTH * TEST_TILE_HEIGHT * 4];

/* What backdrop takes from the rest of the game */

int game_ThreadIndex_704FF0;

static int pixel_size(int material)
{
    assert_true(g_format[material] == TEST_TEXTURE_RGB || g_format[material] == TEST_TEXTURE_RGBA);

    return g_format[material] == TEST_TEXTURE_RGBA ? 4 : 3;
}

static int first_pixel(int material)
{
    const uint8_t *pixel = g_pixels[material];

    return pixel[0] << 16 | pixel[1] << 8 | pixel[2];
}

static void keep_texture(int material, const struct hal_tex_info *texture)
{
    g_format[material] = (uint16_t)texture->texture_format.formatWord;
    memset(g_pixels[material], 0, sizeof(g_pixels[material]));
    memcpy(g_pixels[material], texture->data, (size_t)texture->width * texture->height * pixel_size(material));
}

int16_t __fastcall hal_CreateMaterial_5698B0(struct hal_material *material, struct hal_tex_info *texture, char flags)
{
    (void)material;
    (void)flags;
    assert_int_in_range(g_materials, 0, TEST_MAX_MATERIALS - 1);
    keep_texture(g_materials, texture);

    return (int16_t)g_materials++;
}

int16_t __fastcall hal_UpdateMaterial_569A20(uint16_t material, struct hal_material *properties,
                                             struct hal_tex_info *texture, char flags)
{
    (void)properties;
    (void)flags;
    assert_int_in_range(material, 0, g_materials - 1);
    keep_texture(material, texture);
    ++g_updates;

    return (int16_t)material;
}

/* Not called by a test. */

char __fastcall hal_CaptureScreenshot_56F060(void **outBuffer, uint16_t *outWidth, uint16_t *outHeight, uint8_t *outBpp)
{
    (void)outBuffer;
    (void)outWidth;
    (void)outHeight;
    (void)outBpp;

    return 0;
}

char __fastcall hal_DrawDebugString_56F5C0(const char *str)
{
    (void)str;

    return 0;
}

void layers_Insert_43A665(layers_pool *pool, layer *layer, uint8_t priority)
{
    (void)pool;
    (void)layer;
    (void)priority;
}

void layers_Remove_43A806(layers_pool *pool, const layer *layer)
{
    (void)pool;
    (void)layer;
}

void layers_SetVisible_43A922(const layers_pool *pool, const layer *layer, char visible)
{
    (void)pool;
    (void)layer;
    (void)visible;
}

/* Pictures */

/* A picture in grey; each tile starts with a block of its own value. */
static struct test_jpeg_picture picture_of(int width, int height)
{
    struct test_jpeg_picture picture = {
        .marker = TEST_JPEG_BASELINE,
        .width = width,
        .height = height,
        .components = 1,
        .adobe_transform = TEST_JPEG_NO_ADOBE,
        .pattern = true,
    };

    return picture;
}

static void add_picture(const char *name, int width, int height, int cut)
{
    static struct test_jpeg_file file;
    struct test_jpeg_picture picture = picture_of(width, height);

    test_jpeg_Make(&file, &picture);
    test_gsys_AddFile(&g_package, name, file.data, file.size - cut);
}

/* First pixel of tile (column, row): red, green and blue. */
static int expected_pixel(int column, int row)
{
    struct test_jpeg_picture picture = picture_of(0, 0);
    int grey = test_jpeg_Value(&picture, 0, column * TEST_TILE_WIDTH / 8, row * TEST_TILE_HEIGHT / 8);

    return grey << 16 | grey << 8 | grey;
}

static int group_setup(void **state)
{
    struct gsys_resource_entry *directory;

    (void)state;
    test_gsys_QuietAbort();

    if (!test_gsys_StartSession())
    {
        return -1;
    }

    test_gsys_InitPackage(&g_package);
    directory = test_gsys_OpenDirectory(&g_package, "backdrop");
    add_picture("large", 256, 160, 0);
    add_picture("small", 128, 64, 0);
    add_picture("portrait", 128, 224, 0);
    add_picture("level", 128, 64, 0);
    add_picture("levelalpha", 64, 32, 0);
    add_picture("cut", 128, 64, 10);
    test_gsys_CloseDirectory(&g_package, directory);
    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "data", &g_package);

    if (!test_gsys_WriteArchive(&g_archive) || !test_gsys_StartManager())
    {
        return -1;
    }

    game_ThreadIndex_704FF0 = test_gsys_Thread();
    game_DataResourceId_7051F0 = gsys_RegisterResource_586B90("data");

    return game_DataResourceId_7051F0 == 0 ? 0 : -1;
}

static int group_teardown(void **state)
{
    (void)state;
    test_gsys_StopSession();

    return 0;
}

static int test_setup(void **state)
{
    (void)state;
    g_materials = 0;
    g_updates = 0;

    return 0;
}

static struct backdrop *load(char *name, int flags)
{
    return backdrop_LoadFromJPEG_427070(name, TEST_FORMAT_RGB555, TEST_TILE_WIDTH, TEST_TILE_HEIGHT, flags,
                                        game_ThreadIndex_704FF0);
}

static struct backdrop *create_frame(struct backdrop *source)
{
    return backdrop_CreateFromImageEx_4279F6(source, TEST_FRAME_WIDTH, TEST_FRAME_HEIGHT, 0, 0, 0);
}

/* Tests */

static void test_backdrop_picture_becomes_tiles(void **state)
{
    struct backdrop *b = load("small", 0);

    (void)state;
    assert_int_equal(b->tileCount, 4);
    assert_int_equal(b->layer->xTileCount, 2);
    assert_int_equal(b->layer->yTileCount, 2);
    assert_int_equal(g_materials, 4);

    for (int i = 0; i < 4; ++i)
    {
        assert_int_equal(b->materialIds[i], i);
        assert_int_equal(b->layer->layerMap[i], i);
        assert_int_equal(first_pixel(i), expected_pixel(i % 2, i / 2));
    }
}

/* The number of tiles stays that of the first picture. */
static void test_backdrop_second_picture_may_have_another_size(void **state)
{
    struct backdrop *b = load("large", 0);

    (void)state;
    assert_int_equal(g_materials, 20);
    backdrop_Load_428A77(b, "small");
    assert_int_equal(b->tileCount, 20);
    assert_int_equal(g_materials, 20);
    assert_int_equal(g_updates, 20);

    for (int i = 0; i < 20; ++i)
    {
        assert_int_equal(first_pixel(i), i < 4 ? expected_pixel(i % 2, i / 2) : 0);
    }

    b = load("small", 0);
    backdrop_Load_428A77(b, "large");
    assert_int_equal(b->tileCount, 4);
    assert_int_equal(g_materials, 24);

    /* The first 4 of its tiles, all from its first row. */
    for (int i = 0; i < 4; ++i)
    {
        assert_int_equal(first_pixel(20 + i), expected_pixel(i, 0));
    }
}

/* The menu changes its background tile by tile. */
static void test_backdrop_swap_leaves_tiles_that_only_one_has(void **state)
{
    struct backdrop *more = load("large", 0);
    struct backdrop *fewer = load("small", 0);

    (void)state;

    for (int i = -1; i < 25; ++i)
    {
        backdrop_SwapTile(more, fewer, i);
    }

    for (int i = 0; i < 20; ++i)
    {
        assert_int_equal(more->materialIds[i], i < 4 ? 20 + i : i);
        assert_int_equal(more->layer->layerMap[i], more->materialIds[i]);
        assert_int_equal(backdrop_GetTileMaterial(fewer, i), i < 4 ? i : 3);
    }

    for (int i = 0; i < 4; ++i)
    {
        assert_int_equal(fewer->materialIds[i], i);
    }
}

/* Two pilots have a picture of 14 tiles in a frame of 15. */
static void test_backdrop_portrait_with_fewer_tiles_than_its_frame(void **state)
{
    struct backdrop *background = load("large", 0);
    struct backdrop *frame = create_frame(background);

    (void)state;
    assert_int_equal(frame->tileCount, TEST_FRAME_TILES);
    backdrop_CopyTilesFromSlice_427C52(frame, background, 0);
    backdrop_Load_428A77(frame, "portrait");
    assert_int_equal(g_materials, 20);
    assert_int_equal(first_pixel(13), expected_pixel(1, 6));
    assert_int_equal(first_pixel(14), 0);
}

static void test_backdrop_copy_from_fewer_tiles_stays_in_the_list(void **state)
{
    struct backdrop *background = load("small", 0);
    struct backdrop *frame = create_frame(background);

    (void)state;
    backdrop_CopyTilesFromSlice_427C52(frame, background, 1);

    for (int i = 0; i < TEST_FRAME_TILES; ++i)
    {
        assert_int_equal(frame->materialIds[i], i < 2 ? i + 1 : 3);
        assert_int_equal(frame->layer->layerMap[i], i < 2 ? i + 1 : 3);
    }

    backdrop_Load_428A77(frame, "portrait");
    assert_int_equal(g_materials, 4);
}

static void test_backdrop_copy_from_a_background_without_a_picture(void **state)
{
    struct backdrop *background =
        backdrop_CreateFromImage_42792D(TEST_FORMAT_RGB555, TEST_TILE_WIDTH, TEST_TILE_HEIGHT, 0);
    struct backdrop *frame = create_frame(background);

    (void)state;
    backdrop_CopyTilesFromSlice_427C52(frame, background, 0);

    for (int i = 0; i < TEST_FRAME_TILES; ++i)
    {
        assert_int_equal(frame->materialIds[i], -1);
    }

    backdrop_Load_428A77(frame, "portrait");
    assert_int_equal(g_materials, TEST_FRAME_TILES);
}

/* One value of the alpha picture covers 2 x 2 pixels. */
static void test_backdrop_alpha_picture_goes_into_the_pixels(void **state)
{
    struct test_jpeg_picture picture = picture_of(0, 0);

    (void)state;
    load("level", TEST_FLAG_ALPHA);
    assert_int_equal(g_materials, 4);

    for (int i = 0; i < 4 * TEST_TILE_WIDTH * TEST_TILE_HEIGHT; ++i)
    {
        int tile = i / (TEST_TILE_WIDTH * TEST_TILE_HEIGHT);
        int index = i % (TEST_TILE_WIDTH * TEST_TILE_HEIGHT);
        int x = tile % 2 * TEST_TILE_WIDTH + index % TEST_TILE_WIDTH;
        int y = tile / 2 * TEST_TILE_HEIGHT + index / TEST_TILE_WIDTH;
        const uint8_t *pixel = g_pixels[tile] + 4 * index;
        int grey = test_jpeg_Value(&picture, 0, x / 8, y / 8);

        assert_int_equal(g_format[tile], TEST_TEXTURE_RGBA);
        assert_int_equal(pixel[0], grey);
        assert_int_equal(pixel[1], grey);
        assert_int_equal(pixel[2], grey);
        assert_int_equal(pixel[3], test_jpeg_Value(&picture, 0, x / 16, y / 16));
    }
}

static void load_cut(void)
{
    load("cut", 0);
}

/* The last test: the program that ends keeps its memory. */
static void test_backdrop_damaged_picture_ends_the_program_with_its_name(void **state)
{
    (void)state;
    gsys_SetLogSink(test_gsys_KeepReport);
    assert_true(test_gsys_EndsTheProgram(load_cut));
    assert_non_null(strstr(test_gsys_Report(), "\"backdrop/cut\": Premature end of JPEG file"));
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup(test_backdrop_picture_becomes_tiles, test_setup),
        cmocka_unit_test_setup(test_backdrop_second_picture_may_have_another_size, test_setup),
        cmocka_unit_test_setup(test_backdrop_swap_leaves_tiles_that_only_one_has, test_setup),
        cmocka_unit_test_setup(test_backdrop_portrait_with_fewer_tiles_than_its_frame, test_setup),
        cmocka_unit_test_setup(test_backdrop_copy_from_fewer_tiles_stays_in_the_list, test_setup),
        cmocka_unit_test_setup(test_backdrop_copy_from_a_background_without_a_picture, test_setup),
        cmocka_unit_test_setup(test_backdrop_alpha_picture_goes_into_the_pixels, test_setup),
        cmocka_unit_test_setup(test_backdrop_damaged_picture_ends_the_program_with_its_name, test_setup),
    };

    return cmocka_run_group_tests(tests, group_setup, group_teardown);
}
