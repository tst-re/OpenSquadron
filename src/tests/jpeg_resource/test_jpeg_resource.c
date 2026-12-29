/**
 * @file test_jpeg_resource.c
 * @brief Unit tests of the JPEG decoder for files of DATA.DAT: loading, decoding, freeing and every kind of error.
 *
 * The test makes its own picture: 16 x 16 pixels in grey, the 8 x 8 block at the top left lighter than the rest. Its
 * segments are at fixed offsets, so a test damages one byte. A picture that is refused has to give back all its memory
 * and all handles of gsys.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "gsys_test_session.h"

#include "gsys/memory.h"

/* gsys_test_session.h brings in windows.h, whose INT32 and FAR libjpeg defines again. */
#pragma warning(push)
#pragma warning(disable : 4142 4005)
#include "ijg/ijg.h"
#pragma warning(pop)

#define TEST_PICTURE_SIDE 16
#define TEST_BLOCK_SIDE 8
#define TEST_LIGHT 144
#define TEST_GREY 128

/* Error codes of jpeg_LoadFromResource_436520, see ijg.h. */
#define TEST_NO_RESOURCE 1
#define TEST_READ_FAILED 2
#define TEST_NO_MEMORY 6
#define TEST_BAD_PARAMETER 18
#define TEST_BAD_FORMAT 22

/* Offsets in the picture. */
#define TEST_AT_APP0 3
#define TEST_AT_JFIF_VERSION 11
#define TEST_AT_THUMBNAIL 18
#define TEST_AT_DQT 20
#define TEST_AT_DQT_ID (TEST_AT_DQT + 4)
#define TEST_AT_SOF (TEST_AT_DQT + 69)
#define TEST_AT_SOF_PRECISION (TEST_AT_SOF + 4)
#define TEST_AT_SOF_COMPONENTS (TEST_AT_SOF + 9)
#define TEST_AT_SOF_ID (TEST_AT_SOF + 10)
#define TEST_AT_SOF_SAMPLING (TEST_AT_SOF + 11)
#define TEST_AT_DHT_DC (TEST_AT_SOF + 13)
#define TEST_AT_DHT_DC_ID (TEST_AT_DHT_DC + 4)
#define TEST_AT_DHT_AC (TEST_AT_DHT_DC + 23)
#define TEST_AT_DHT_AC_ID (TEST_AT_DHT_AC + 4)
#define TEST_AT_DHT_AC_COUNTS (TEST_AT_DHT_AC + 5)
#define TEST_AT_SOS (TEST_AT_DHT_AC + 22)
#define TEST_AT_SOS_ID (TEST_AT_SOS + 5)
#define TEST_AT_SOS_SPECTRAL_END (TEST_AT_SOS + 8)
#define TEST_PICTURE_SIZE (TEST_AT_SOS + 15)

/* Free memory at which the decoder has its tables and the file, but not yet the Huffman tables. */
#define TEST_SMALL_BLOCKS_AT 11000

/* Room behind the picture for a decoder that reads on. */
#define TEST_PADDING 64

extern int game_DataResourceId_7051F0;

static uint8_t g_picture[TEST_PICTURE_SIZE + TEST_PADDING];
static struct test_gsys_archive g_archive;
static int g_free_memory;

/* The picture */

static int put(int at, const void *bytes, int size)
{
    memcpy(g_picture + at, bytes, (size_t)size);
    return at + size;
}

static void make_picture(void)
{
    static const uint8_t start[] = {0xFF, 0xD8, 0xFF, 0xE0, 0, 16, 'J', 'F', 'I', 'F', 0, 1, 1, 0, 0, 1, 0, 1, 0, 0};
    static const uint8_t dqt[] = {0xFF, 0xDB, 0, 67, 0};
    static const uint8_t sof[] = {0xFF, 0xC0, 0, 11, 8, 0, TEST_PICTURE_SIDE, 0, TEST_PICTURE_SIDE, 1, 1, 0x11, 0};
    /* Two codes of 2 bits: 00 = no change of the brightness, 01 = a change of 5 bits. */
    static const uint8_t dht_dc[] = {0xFF, 0xC4, 0, 21, 0x00, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5};
    /* One code of 1 bit: 0 = end of the block. */
    static const uint8_t dht_ac[] = {0xFF, 0xC4, 0, 20, 0x10, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    static const uint8_t sos[] = {0xFF, 0xDA, 0, 8, 1, 1, 0x00, 0, 63, 0};
    /* 01 10000 0, 01 01111 0, 00 0, 00 0: brightness +16, -16, 0, 0. */
    static const uint8_t scan[] = {0x60, 0x5E, 0x03, 0xFF, 0xD9};
    int at = 0;

    memset(g_picture, 0, sizeof(g_picture));
    at = put(at, start, sizeof(start));
    assert_int_equal(at, TEST_AT_DQT);
    at = put(at, dqt, sizeof(dqt));
    memset(g_picture + at, 8, 64);
    at += 64;
    assert_int_equal(at, TEST_AT_SOF);
    at = put(at, sof, sizeof(sof));
    assert_int_equal(at, TEST_AT_DHT_DC);
    at = put(at, dht_dc, sizeof(dht_dc));
    assert_int_equal(at, TEST_AT_DHT_AC);
    at = put(at, dht_ac, sizeof(dht_ac));
    assert_int_equal(at, TEST_AT_SOS);
    at = put(at, sos, sizeof(sos));
    at = put(at, scan, sizeof(scan));
    assert_int_equal(at, TEST_PICTURE_SIZE);
}

/* Writes an archive with the picture as it is now and registers its package. */
static void write_picture(void)
{
    static struct test_gsys_package package;

    test_gsys_StopManager();
    test_gsys_InitPackage(&package);
    test_gsys_AddFile(&package, "picture", g_picture, sizeof(g_picture));
    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "data", &package);
    assert_true(test_gsys_WriteArchive(&g_archive));
    assert_true(test_gsys_StartManager());
    game_DataResourceId_7051F0 = gsys_RegisterResource_586B90("data");
    assert_int_equal(game_DataResourceId_7051F0, 0);
    g_free_memory = gsys_GetCurrentFreeMemory_584B00();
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

static int picture_setup(void **state)
{
    (void)state;
    test_gsys_UnlockData();
    make_picture();
    write_picture();
    return 0;
}

/* Calls */

static jpeg_load_params grey_params(void)
{
    jpeg_load_params params;

    memset(&params, 0, sizeof(params));
    params.width = TEST_PICTURE_SIDE;
    params.height = TEST_PICTURE_SIDE;
    params.colorFormat = 5;
    return params;
}

static jpeg_lib_state *load(const char *path, jpeg_load_params *params, char *error)
{
    *error = 99;
    return jpeg_LoadFromResource_436520(path, params, error, test_gsys_Thread());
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

static void assert_refused(int expected_error)
{
    jpeg_load_params params = grey_params();
    char error;

    assert_null(load("picture", &params, &error));
    assert_int_equal(error, expected_error);
    assert_nothing_kept();
}

/* The picture with one byte changed is refused. */
static void assert_damage_is_refused(int at, uint8_t value, int expected_error)
{
    make_picture();
    g_picture[at] = value;
    write_picture();
    assert_refused(expected_error);
}

/* Tests */

static void test_jpeg_picture_is_decoded(void **state)
{
    jpeg_load_params params = grey_params();
    uint8_t pixels[TEST_PICTURE_SIDE * TEST_PICTURE_SIDE];
    jpeg_lib_state *picture;
    char error;

    (void)state;
    picture = load("picture", &params, &error);
    assert_non_null(picture);
    assert_int_equal(error, 0);
    assert_int_equal(picture->imageWidth, TEST_PICTURE_SIDE);
    assert_int_equal(picture->imageHeight, TEST_PICTURE_SIDE);
    assert_int_equal(jpeg_lib_DecodeScanlines_43840B(picture, pixels), 1);

    for (int i = 0; i < TEST_PICTURE_SIDE * TEST_PICTURE_SIDE; ++i)
    {
        bool is_light = i % TEST_PICTURE_SIDE < TEST_BLOCK_SIDE && i / TEST_PICTURE_SIDE < TEST_BLOCK_SIDE;

        assert_int_equal(pixels[i], is_light ? TEST_LIGHT : TEST_GREY);
    }

    jpeg_lib_FreeState_436B08(picture);
}

static void test_jpeg_FreeState_gives_back_all_memory(void **state)
{
    jpeg_load_params params = grey_params();
    char error;

    (void)state;
    jpeg_lib_FreeState_436B08(load("picture", &params, &error));
    assert_int_equal(error, 0);
    assert_nothing_kept();
}

static void test_jpeg_missing_file(void **state)
{
    jpeg_load_params params = grey_params();
    char error;

    (void)state;
    assert_null(load("missing", &params, &error));
    assert_int_equal(error, TEST_NO_RESOURCE);
    assert_nothing_kept();
}

static void test_jpeg_read_error(void **state)
{
    jpeg_load_params params = grey_params();
    char error;

    (void)state;
    assert_true(test_gsys_LockData(0, TEST_MAX_ARCHIVE));
    assert_null(load("picture", &params, &error));
    test_gsys_UnlockData();
    assert_int_equal(error, TEST_READ_FAILED);
    assert_nothing_kept();
}

static void test_jpeg_bad_parameters(void **state)
{
    jpeg_load_params params = grey_params();
    char error;

    (void)state;
    params.allocFlags = 1;
    assert_null(load("picture", &params, &error));
    assert_int_equal(error, TEST_BAD_PARAMETER);
    assert_nothing_kept();

    params = grey_params();
    params.colorFormat = 1;
    assert_null(load("picture", &params, &error));
    assert_int_equal(error, TEST_BAD_FORMAT);
    assert_nothing_kept();
}

static void test_jpeg_damaged_segments(void **state)
{
    (void)state;
    assert_damage_is_refused(0, 0x00, 3);
    assert_damage_is_refused(TEST_AT_APP0, 0xE1, 3);
    assert_damage_is_refused(TEST_AT_JFIF_VERSION + 1, 2, 4);
    assert_damage_is_refused(TEST_AT_SOF + 1, 0xC2, 5);
    assert_damage_is_refused(TEST_AT_THUMBNAIL, 1, 7);
    assert_damage_is_refused(TEST_AT_DQT_ID, 4, 9);
    assert_damage_is_refused(TEST_AT_SOF_PRECISION, 12, 10);
    assert_damage_is_refused(TEST_AT_DQT + 1, 0xDC, 11);
    assert_damage_is_refused(TEST_AT_SOF_COMPONENTS, 2, 12);
    assert_damage_is_refused(TEST_AT_DHT_DC_ID, 2, 13);
    assert_damage_is_refused(TEST_AT_SOF_ID, 2, 19);
}

/* From here on the decoder has allocated Huffman tables or sample buffers. */
static void test_jpeg_damaged_scan_header(void **state)
{
    (void)state;
    assert_damage_is_refused(TEST_AT_SOS_ID, 2, 14);
    assert_damage_is_refused(TEST_AT_SOS_SPECTRAL_END, 62, 14);
    assert_damage_is_refused(TEST_AT_DHT_AC_ID, 0x11, 15);
    assert_damage_is_refused(TEST_AT_SOF_SAMPLING, 0x55, 17);
}

/* Three codes of 1 bit do not exist: the table fails after its first buffer. */
static void test_jpeg_failed_huffman_table_gives_back_its_first_buffer(void **state)
{
    (void)state;
    assert_damage_is_refused(TEST_AT_DHT_AC_COUNTS, 3, 16);
}

/* A picture may define a table again. */
static void test_jpeg_table_defined_twice(void **state)
{
    jpeg_load_params params = grey_params();
    jpeg_lib_state *picture;
    char error;

    (void)state;
    /* The segment for DC comes twice, and the one for AC is behind the second. */
    memmove(g_picture + TEST_AT_DHT_AC, g_picture + TEST_AT_DHT_DC, TEST_PICTURE_SIZE - TEST_AT_DHT_DC);
    write_picture();
    picture = load("picture", &params, &error);
    assert_non_null(picture);
    jpeg_lib_FreeState_436B08(picture);
    assert_nothing_kept();
}

/* The memory runs out at every allocation of the decoder in turn. Those of the Huffman tables have a few bytes each. */
static void test_jpeg_out_of_memory(void **state)
{
    jpeg_load_params params = grey_params();
    int failures = 0;

    (void)state;

    for (int available = 0;; available += available < TEST_SMALL_BLOCKS_AT ? 64 : 1)
    {
        void *block = gsys_Malloc_5846F0((unsigned int)(g_free_memory - available), 0);
        jpeg_lib_state *picture;
        char error;

        assert_non_null(block);
        picture = load("picture", &params, &error);
        jpeg_lib_FreeState_436B08(picture);
        gsys_free_584960(block);
        assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), g_free_memory);

        if (picture != NULL)
        {
            break;
        }

        assert_int_equal(error, TEST_NO_MEMORY);
        ++failures;
    }

    assert_true(failures > 100);
    assert_nothing_kept();
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup(test_jpeg_picture_is_decoded, picture_setup),
        cmocka_unit_test_setup(test_jpeg_FreeState_gives_back_all_memory, picture_setup),
        cmocka_unit_test_setup(test_jpeg_missing_file, picture_setup),
        cmocka_unit_test_setup(test_jpeg_read_error, picture_setup),
        cmocka_unit_test_setup(test_jpeg_bad_parameters, picture_setup),
        cmocka_unit_test_setup(test_jpeg_damaged_segments, picture_setup),
        cmocka_unit_test_setup(test_jpeg_damaged_scan_header, picture_setup),
        cmocka_unit_test_setup(test_jpeg_failed_huffman_table_gives_back_its_first_buffer, picture_setup),
        cmocka_unit_test_setup(test_jpeg_table_defined_twice, picture_setup),
        cmocka_unit_test_setup(test_jpeg_out_of_memory, picture_setup),
    };

    return cmocka_run_group_tests_name("jpeg_resource", tests, group_setup, group_teardown);
}
