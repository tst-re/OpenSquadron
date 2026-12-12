/**
 * @file test_exedata.c
 * @brief Unit tests of the exedata library: CRC-32 and file check, PE address mapping, extraction from a synthetic
 *        executable (also damaged ones), the placeholder sheet and placeholder loading. One data-level test reads the
 *        player's executable named by the OsqGameExe environment variable and is skipped when it is not set.
 */

/* fopen and getenv are used as in standard C; MSVC would otherwise ask for its _s variants. */
#define _CRT_SECURE_NO_WARNINGS

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "exedata/exedata.h"

/* Synthetic executable: PE headers at 0x80 and one section that holds every item at the real addresses. */
#define TEST_IMAGE_BASE 0x400000u
#define TEST_SECTION_RVA 0x1EB000u
#define TEST_SECTION_RAW 0x400u
#define TEST_SECTION_SIZE 0x48000u
#define TEST_IMAGE_SIZE (TEST_SECTION_RAW + TEST_SECTION_SIZE)
#define TEST_PE_OFFSET 0x80u
#define TEST_SECTION_HEADER (TEST_PE_OFFSET + 24u + 0xE0u)

#define TEST_VA_CREDITS 0x5EB3E0u
#define TEST_VA_COPYRIGHT 0x5F2ED0u
#define TEST_VA_LINES 0x5F3000u

static const uint32_t test_SheetVas[EXEDATA_SHEET_COUNT] = {0x61A648u, 0x61EE50u, 0x6240A0u, 0x629B60u, 0x62DF68u};

/* Destinations, with the sizes the engine symbols have. */
static unsigned char test_Font0[18435];
static unsigned char test_Font1[21067];
static unsigned char test_Font2[23227];
static unsigned char test_Font3[12044];
static unsigned char test_Pageres[18435];
static const char *test_Credits;
static const char *test_Copyright[EXEDATA_COPYRIGHT_BLOCKS][EXEDATA_COPYRIGHT_LINES];

static void test_Write32(unsigned char *p, uint32_t value)
{
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
    p[2] = (unsigned char)(value >> 16);
    p[3] = (unsigned char)(value >> 24);
}

static uint32_t test_Offset(uint32_t va)
{
    return TEST_SECTION_RAW + (va - TEST_IMAGE_BASE - TEST_SECTION_RVA);
}

static void test_LineText(char *buffer, size_t size, int block, int line)
{
    snprintf(buffer, size, "line %d.%d", block, line);
}

/* Builds the synthetic executable; the caller frees it. */
static unsigned char *test_BuildImage(void)
{
    static const char credits[] = "#m:0#s:1credits";
    unsigned char *image = calloc(1, TEST_IMAGE_SIZE);
    int block;
    int line;
    int i;

    assert_non_null(image);
    test_Write32(image + 0x3C, TEST_PE_OFFSET);
    memcpy(image + TEST_PE_OFFSET, "PE\0\0", 4);
    image[TEST_PE_OFFSET + 6] = 1;     /* one section */
    image[TEST_PE_OFFSET + 20] = 0xE0; /* optional header size */
    test_Write32(image + TEST_PE_OFFSET + 24 + 28, TEST_IMAGE_BASE);
    test_Write32(image + TEST_SECTION_HEADER + 12, TEST_SECTION_RVA);
    test_Write32(image + TEST_SECTION_HEADER + 16, TEST_SECTION_SIZE);
    test_Write32(image + TEST_SECTION_HEADER + 20, TEST_SECTION_RAW);

    memcpy(image + test_Offset(TEST_VA_CREDITS), credits, sizeof(credits));
    for (block = 0; block < EXEDATA_COPYRIGHT_BLOCKS; block++)
    {
        for (line = 0; line < EXEDATA_COPYRIGHT_LINES; line++)
        {
            uint32_t index = (uint32_t)(block * EXEDATA_COPYRIGHT_LINES + line);
            uint32_t va = TEST_VA_LINES + 16u * index;

            test_Write32(image + test_Offset(TEST_VA_COPYRIGHT) + 4u * index, va);
            test_LineText((char *)image + test_Offset(va), 16, block, line);
        }
    }

    for (i = 0; i < EXEDATA_SHEET_COUNT; i++)
    {
        unsigned char *sheet = image + test_Offset(test_SheetVas[i]);

        memset(sheet, 0x10 + i, exedata_SheetSize((enum exedata_sheet)i));
        memcpy(sheet, "PRes", 4);
    }

    return image;
}

static struct exedata_targets test_Targets(void)
{
    struct exedata_targets targets;

    memset(&targets, 0, sizeof(targets));
    targets.sheets[EXEDATA_SHEET_GUI_FONT0] = test_Font0;
    targets.sheetSizes[EXEDATA_SHEET_GUI_FONT0] = sizeof(test_Font0);
    targets.sheets[EXEDATA_SHEET_GUI_FONT1] = test_Font1;
    targets.sheetSizes[EXEDATA_SHEET_GUI_FONT1] = sizeof(test_Font1);
    targets.sheets[EXEDATA_SHEET_GUI_FONT2] = test_Font2;
    targets.sheetSizes[EXEDATA_SHEET_GUI_FONT2] = sizeof(test_Font2);
    targets.sheets[EXEDATA_SHEET_GUI_FONT3] = test_Font3;
    targets.sheetSizes[EXEDATA_SHEET_GUI_FONT3] = sizeof(test_Font3);
    targets.sheets[EXEDATA_SHEET_PAGERES] = test_Pageres;
    targets.sheetSizes[EXEDATA_SHEET_PAGERES] = sizeof(test_Pageres);
    targets.credits = &test_Credits;
    targets.copyright[0] = test_Copyright[0];
    targets.copyright[1] = test_Copyright[1];

    return targets;
}

/* Fills the destinations with a marker, to see whether a call wrote to them. */
static int test_ResetTargets(void **state)
{
    static const char marker[] = "unchanged";
    int block;
    int line;

    (void)state;
    memset(test_Font0, 0xEE, sizeof(test_Font0));
    memset(test_Font1, 0xEE, sizeof(test_Font1));
    memset(test_Font2, 0xEE, sizeof(test_Font2));
    memset(test_Font3, 0xEE, sizeof(test_Font3));
    memset(test_Pageres, 0xEE, sizeof(test_Pageres));
    test_Credits = marker;
    for (block = 0; block < EXEDATA_COPYRIGHT_BLOCKS; block++)
    {
        for (line = 0; line < EXEDATA_COPYRIGHT_LINES; line++)
        {
            test_Copyright[block][line] = marker;
        }
    }

    return 0;
}

static void assert_targets_unchanged(void)
{
    assert_int_equal(test_Font0[0], 0xEE);
    assert_int_equal(test_Pageres[sizeof(test_Pageres) - 1], 0xEE);
    assert_string_equal(test_Credits, "unchanged");
    assert_string_equal(test_Copyright[1][9], "unchanged");
}

/* exedata_Crc32, exedata_CheckImage */

static void test_exedata_Crc32_matches_the_standard_check_value(void **state)
{
    (void)state;
    assert_int_equal(exedata_Crc32((const unsigned char *)"123456789", 9), 0xCBF43926u);
    assert_int_equal(exedata_Crc32(NULL, 0), 0u);
}

static void test_exedata_CheckImage_rejects_null_size_and_checksum(void **state)
{
    unsigned char *image = calloc(1, EXEDATA_FILE_SIZE);

    (void)state;
    assert_non_null(image);
    assert_int_equal(exedata_CheckImage(NULL, EXEDATA_FILE_SIZE), EXEDATA_ERR_ARGUMENT);
    assert_int_equal(exedata_CheckImage(image, EXEDATA_FILE_SIZE - 1), EXEDATA_ERR_SIZE);
    assert_int_equal(exedata_CheckImage(image, 0), EXEDATA_ERR_SIZE);
    assert_int_equal(exedata_CheckImage(image, EXEDATA_FILE_SIZE), EXEDATA_ERR_CHECKSUM);
    free(image);
}

/* exedata_VaToOffset */

static void test_exedata_VaToOffset_maps_inside_the_section(void **state)
{
    unsigned char *image = test_BuildImage();
    uint32_t last = TEST_IMAGE_BASE + TEST_SECTION_RVA + TEST_SECTION_SIZE - 4;
    uint32_t offset = 0;

    (void)state;
    assert_int_equal(exedata_VaToOffset(image, TEST_IMAGE_SIZE, TEST_VA_CREDITS, 4, &offset), 1);
    assert_int_equal(offset, test_Offset(TEST_VA_CREDITS));
    assert_int_equal(exedata_VaToOffset(image, TEST_IMAGE_SIZE, last, 4, &offset), 1);
    assert_int_equal(offset, TEST_IMAGE_SIZE - 4);
    free(image);
}

static void test_exedata_VaToOffset_rejects_ranges_outside_the_section(void **state)
{
    unsigned char *image = test_BuildImage();
    uint32_t end = TEST_IMAGE_BASE + TEST_SECTION_RVA + TEST_SECTION_SIZE;
    uint32_t offset;

    (void)state;
    assert_int_equal(exedata_VaToOffset(image, TEST_IMAGE_SIZE, end - 4, 5, &offset), 0);
    assert_int_equal(exedata_VaToOffset(image, TEST_IMAGE_SIZE, end, 1, &offset), 0);
    assert_int_equal(exedata_VaToOffset(image, TEST_IMAGE_SIZE, TEST_IMAGE_BASE - 1, 1, &offset), 0);
    assert_int_equal(exedata_VaToOffset(image, TEST_IMAGE_SIZE, TEST_IMAGE_BASE + TEST_SECTION_RVA - 1, 1, &offset), 0);
    assert_int_equal(exedata_VaToOffset(image, TEST_IMAGE_SIZE, 0xFFFFFFFFu, 0xFFFFFFFFu, &offset), 0);
    free(image);
}

static void test_exedata_VaToOffset_rejects_damaged_headers(void **state)
{
    unsigned char *image = test_BuildImage();
    uint32_t offset;

    (void)state;
    /* Too small for a DOS header; NULL arguments. */
    assert_int_equal(exedata_VaToOffset(image, 0x3F, TEST_VA_CREDITS, 1, &offset), 0);
    assert_int_equal(exedata_VaToOffset(NULL, TEST_IMAGE_SIZE, TEST_VA_CREDITS, 1, &offset), 0);
    assert_int_equal(exedata_VaToOffset(image, TEST_IMAGE_SIZE, TEST_VA_CREDITS, 1, NULL), 0);

    /* Section raw data past the end of the file. */
    assert_int_equal(exedata_VaToOffset(image, TEST_IMAGE_SIZE - 1, TEST_VA_CREDITS, 1, &offset), 0);

    /* Section table past the end of the file. */
    assert_int_equal(exedata_VaToOffset(image, TEST_SECTION_HEADER + 39, TEST_VA_CREDITS, 1, &offset), 0);

    /* Too many sections for the file. */
    image[TEST_PE_OFFSET + 6] = 0xFF;
    image[TEST_PE_OFFSET + 7] = 0xFF;
    assert_int_equal(exedata_VaToOffset(image, TEST_IMAGE_SIZE, TEST_VA_CREDITS, 1, &offset), 0);
    image[TEST_PE_OFFSET + 6] = 1;
    image[TEST_PE_OFFSET + 7] = 0;

    /* Optional header too small to hold the image base. */
    image[TEST_PE_OFFSET + 20] = 0x10;
    assert_int_equal(exedata_VaToOffset(image, TEST_IMAGE_SIZE, TEST_VA_CREDITS, 1, &offset), 0);
    image[TEST_PE_OFFSET + 20] = 0xE0;

    /* Bad signature. */
    image[TEST_PE_OFFSET] = 'X';
    assert_int_equal(exedata_VaToOffset(image, TEST_IMAGE_SIZE, TEST_VA_CREDITS, 1, &offset), 0);
    image[TEST_PE_OFFSET] = 'P';

    /* PE header offset past the end of the file. */
    test_Write32(image + 0x3C, 0xFFFFFFF0u);
    assert_int_equal(exedata_VaToOffset(image, TEST_IMAGE_SIZE, TEST_VA_CREDITS, 1, &offset), 0);
    free(image);
}

/* exedata_SheetSize */

static void test_exedata_SheetSize_gives_the_executable_sizes(void **state)
{
    (void)state;
    assert_int_equal(exedata_SheetSize(EXEDATA_SHEET_GUI_FONT0), 18435);
    assert_int_equal(exedata_SheetSize(EXEDATA_SHEET_GUI_FONT1), 21067);
    assert_int_equal(exedata_SheetSize(EXEDATA_SHEET_GUI_FONT2), 23227);
    assert_int_equal(exedata_SheetSize(EXEDATA_SHEET_GUI_FONT3), 12044);
    assert_int_equal(exedata_SheetSize(EXEDATA_SHEET_PAGERES), 18435);
    assert_int_equal(exedata_SheetSize(EXEDATA_SHEET_COUNT), 0);
}

/* exedata_Extract */

static void test_exedata_Extract_fills_every_target(void **state)
{
    unsigned char *image = test_BuildImage();
    struct exedata_targets targets = test_Targets();
    char expected[16];
    int block;
    int line;

    (void)state;
    assert_int_equal(exedata_Extract(image, TEST_IMAGE_SIZE, &targets), EXEDATA_OK);
    assert_memory_equal(test_Font0, image + test_Offset(test_SheetVas[0]), sizeof(test_Font0));
    assert_memory_equal(test_Font1, image + test_Offset(test_SheetVas[1]), sizeof(test_Font1));
    assert_memory_equal(test_Font2, image + test_Offset(test_SheetVas[2]), sizeof(test_Font2));
    assert_memory_equal(test_Font3, image + test_Offset(test_SheetVas[3]), sizeof(test_Font3));
    assert_memory_equal(test_Pageres, image + test_Offset(test_SheetVas[4]), sizeof(test_Pageres));
    assert_ptr_equal(test_Credits, (const char *)image + test_Offset(TEST_VA_CREDITS));
    for (block = 0; block < EXEDATA_COPYRIGHT_BLOCKS; block++)
    {
        for (line = 0; line < EXEDATA_COPYRIGHT_LINES; line++)
        {
            test_LineText(expected, sizeof(expected), block, line);
            assert_string_equal(test_Copyright[block][line], expected);
        }
    }

    free(image);
}

static void test_exedata_Extract_truncated_file_leaves_targets(void **state)
{
    unsigned char *image = test_BuildImage();
    struct exedata_targets targets = test_Targets();

    (void)state;
    assert_int_equal(exedata_Extract(image, TEST_IMAGE_SIZE - 1, &targets), EXEDATA_ERR_LAYOUT);
    assert_int_equal(exedata_Extract(image, 0x40, &targets), EXEDATA_ERR_LAYOUT);
    assert_targets_unchanged();
    free(image);
}

static void test_exedata_Extract_text_without_end_is_layout_error(void **state)
{
    unsigned char *image = test_BuildImage();
    struct exedata_targets targets = test_Targets();

    (void)state;
    memset(image + test_Offset(TEST_VA_CREDITS), 'x', 16385);
    assert_int_equal(exedata_Extract(image, TEST_IMAGE_SIZE, &targets), EXEDATA_ERR_LAYOUT);
    assert_targets_unchanged();
    free(image);
}

static void test_exedata_Extract_text_running_to_file_end_is_layout_error(void **state)
{
    unsigned char *image = test_BuildImage();
    struct exedata_targets targets = test_Targets();
    uint32_t last = TEST_IMAGE_BASE + TEST_SECTION_RVA + TEST_SECTION_SIZE - 2;

    (void)state;
    /* The last copyright line points at the last two bytes of the file, which hold no NUL. */
    image[TEST_IMAGE_SIZE - 2] = 'x';
    image[TEST_IMAGE_SIZE - 1] = 'x';
    test_Write32(image + test_Offset(TEST_VA_COPYRIGHT) + 4u * 19u, last);
    assert_int_equal(exedata_Extract(image, TEST_IMAGE_SIZE, &targets), EXEDATA_ERR_LAYOUT);
    assert_targets_unchanged();
    free(image);
}

static void test_exedata_Extract_line_pointer_outside_is_layout_error(void **state)
{
    unsigned char *image = test_BuildImage();
    struct exedata_targets targets = test_Targets();

    (void)state;
    test_Write32(image + test_Offset(TEST_VA_COPYRIGHT) + 4u * 7u, 0x00001000u);
    assert_int_equal(exedata_Extract(image, TEST_IMAGE_SIZE, &targets), EXEDATA_ERR_LAYOUT);
    assert_targets_unchanged();
    free(image);
}

static void test_exedata_Extract_sheet_without_magic_is_layout_error(void **state)
{
    unsigned char *image = test_BuildImage();
    struct exedata_targets targets = test_Targets();

    (void)state;
    image[test_Offset(test_SheetVas[EXEDATA_SHEET_GUI_FONT2])] = 'X';
    assert_int_equal(exedata_Extract(image, TEST_IMAGE_SIZE, &targets), EXEDATA_ERR_LAYOUT);
    assert_targets_unchanged();
    free(image);
}

static void test_exedata_Extract_rejects_bad_targets(void **state)
{
    unsigned char *image = test_BuildImage();
    struct exedata_targets targets = test_Targets();

    (void)state;
    assert_int_equal(exedata_Extract(NULL, TEST_IMAGE_SIZE, &targets), EXEDATA_ERR_ARGUMENT);
    assert_int_equal(exedata_Extract(image, TEST_IMAGE_SIZE, NULL), EXEDATA_ERR_ARGUMENT);
    targets.sheetSizes[EXEDATA_SHEET_GUI_FONT3] = 100;
    assert_int_equal(exedata_Extract(image, TEST_IMAGE_SIZE, &targets), EXEDATA_ERR_ARGUMENT);
    targets = test_Targets();
    targets.copyright[1] = NULL;
    assert_int_equal(exedata_Extract(image, TEST_IMAGE_SIZE, &targets), EXEDATA_ERR_ARGUMENT);
    targets = test_Targets();
    targets.credits = NULL;
    assert_int_equal(exedata_Extract(image, TEST_IMAGE_SIZE, &targets), EXEDATA_ERR_ARGUMENT);
    assert_targets_unchanged();
    free(image);
}

/* exedata_BuildPlaceholderSheet */

static uint32_t test_ReadBe32(const unsigned char *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void test_exedata_BuildPlaceholderSheet_is_a_valid_sheet_of_128_frames(void **state)
{
    static unsigned char sheet[12044];
    static unsigned char pixels[772 * 10];
    size_t size;
    size_t in;
    size_t out = 0;
    int frames = 0;
    int x;
    int y;

    (void)state;
    size = exedata_BuildPlaceholderSheet(sheet, sizeof(sheet));
    assert_int_equal(size, 5180);
    assert_memory_equal(sheet, "PRes", 4);
    assert_int_equal((sheet[0x0A] << 8) | sheet[0x0B], 772);
    assert_int_equal((sheet[0x0C] << 8) | sheet[0x0D], 10);
    assert_int_equal(test_ReadBe32(sheet + 0x10), size - 0x422);
    assert_int_equal(test_ReadBe32(sheet + 0x14), sizeof(pixels));
    assert_int_equal(sheet[0x22 + 4 * 255], 0xFF);

    /* Decode the RLE stream; it must end exactly at the end of the sheet. */
    for (in = 0x422; out < sizeof(pixels);)
    {
        unsigned char header = sheet[in++];
        size_t count = (size_t)(header >> 1) + 1;

        assert_true(out + count <= sizeof(pixels));
        if (header & 1)
        {
            memset(pixels + out, sheet[in++], count);
        }
        else
        {
            memcpy(pixels + out, sheet + in, count);
            in += count;
        }

        out += count;
    }
    assert_int_equal(in, size);

    /* Background on the edges; frames of 5x8 pixels starting at x = 1 + 6 i, y = 1. */
    for (x = 0; x < 772; x++)
    {
        assert_int_equal(pixels[x], 0);
        assert_int_equal(pixels[9 * 772 + x], 0);
    }
    for (y = 0; y < 10; y++)
    {
        assert_int_equal(pixels[y * 772], 0);
        assert_int_equal(pixels[y * 772 + 771], 0);
    }
    for (x = 1; x < 772; x++)
    {
        if (pixels[772 + x] != 0 && pixels[772 + x - 1] == 0)
        {
            int width = 0;

            assert_int_equal(x, 1 + 6 * frames);
            while (pixels[772 + x + width] != 0)
            {
                width++;
            }
            assert_int_equal(width, 5);
            for (y = 1; y <= 8; y++)
            {
                assert_int_equal(pixels[y * 772 + x], frames == 32 ? 1 : 0xFF);
            }
            frames++;
        }
    }
    assert_int_equal(frames, 128);
}

static void test_exedata_BuildPlaceholderSheet_rejects_small_buffers(void **state)
{
    static unsigned char sheet[5180];

    (void)state;
    assert_int_equal(exedata_BuildPlaceholderSheet(NULL, sizeof(sheet)), 0);
    assert_int_equal(exedata_BuildPlaceholderSheet(sheet, 0x421), 0);
    assert_int_equal(exedata_BuildPlaceholderSheet(sheet, sizeof(sheet) - 1), 0);
    assert_int_equal(exedata_BuildPlaceholderSheet(sheet, sizeof(sheet)), sizeof(sheet));
}

/* exedata_LoadPlaceholders */

static void test_exedata_LoadPlaceholders_fills_every_target(void **state)
{
    static unsigned char expected[5180];
    struct exedata_targets targets = test_Targets();
    size_t i;
    int block;
    int line;

    (void)state;
    assert_int_equal(exedata_BuildPlaceholderSheet(expected, sizeof(expected)), sizeof(expected));
    assert_int_equal(exedata_LoadPlaceholders(&targets), EXEDATA_OK);
    assert_memory_equal(test_Font0, expected, sizeof(expected));
    assert_memory_equal(test_Font3, expected, sizeof(expected));
    assert_memory_equal(test_Pageres, expected, sizeof(expected));
    for (i = sizeof(expected); i < sizeof(test_Font2); i++)
    {
        assert_int_equal(test_Font2[i], 0);
    }
    assert_string_equal(test_Credits, "#q");
    for (block = 0; block < EXEDATA_COPYRIGHT_BLOCKS; block++)
    {
        for (line = 0; line < EXEDATA_COPYRIGHT_LINES; line++)
        {
            assert_string_equal(test_Copyright[block][line], "");
        }
    }

    targets.sheets[EXEDATA_SHEET_PAGERES] = NULL;
    assert_int_equal(exedata_LoadPlaceholders(&targets), EXEDATA_ERR_ARGUMENT);
    assert_int_equal(exedata_LoadPlaceholders(NULL), EXEDATA_ERR_ARGUMENT);
}

/* exedata_ResultText */

static void test_exedata_ResultText_names_every_result(void **state)
{
    (void)state;
    assert_string_equal(exedata_ResultText(EXEDATA_OK), "ok");
    assert_string_equal(exedata_ResultText(EXEDATA_ERR_CHECKSUM), "unexpected checksum");
    assert_string_equal(exedata_ResultText((enum exedata_result)99), "unknown result");
}

/* Data level: the player's executable, when OsqGameExe names it. */

/* CRC-32 of the ten lines of one copyright variant, each with its NUL, one after the other. */
static uint32_t test_CopyrightCrc(int block)
{
    static unsigned char buffer[4096];
    size_t used = 0;
    int line;

    for (line = 0; line < EXEDATA_COPYRIGHT_LINES; line++)
    {
        size_t length = strlen(test_Copyright[block][line]) + 1;

        assert_true(used + length <= sizeof(buffer));
        memcpy(buffer + used, test_Copyright[block][line], length);
        used += length;
    }

    return exedata_Crc32(buffer, used);
}

static void test_exedata_game_executable_extracts(void **state)
{
    const char *path = getenv("OsqGameExe");
    struct exedata_targets targets = test_Targets();
    unsigned char *image;
    FILE *file;
    size_t got;

    (void)state;
    if (path == NULL || path[0] == '\0')
    {
        skip();
    }

    file = fopen(path, "rb");
    assert_non_null(file);
    image = malloc(EXEDATA_FILE_SIZE + 1);
    assert_non_null(image);
    got = fread(image, 1, EXEDATA_FILE_SIZE + 1, file);
    fclose(file);

    assert_int_equal(exedata_CheckImage(image, got), EXEDATA_OK);
    assert_int_equal(exedata_Extract(image, got, &targets), EXEDATA_OK);

    /* Checksums of the items as the engine used them before they were read at run time. */
    assert_int_equal(exedata_Crc32(test_Font0, sizeof(test_Font0)), 0x37E7C829u);
    assert_int_equal(exedata_Crc32(test_Font1, sizeof(test_Font1)), 0x6A7FBBB2u);
    assert_int_equal(exedata_Crc32(test_Font2, sizeof(test_Font2)), 0x3F4A78F7u);
    assert_int_equal(exedata_Crc32(test_Font3, sizeof(test_Font3)), 0x01C15AD1u);
    assert_int_equal(exedata_Crc32(test_Pageres, sizeof(test_Pageres)), 0x37E7C829u);
    assert_int_equal(strlen(test_Credits), 6435);
    assert_int_equal(exedata_Crc32((const unsigned char *)test_Credits, 6435), 0x53C4490Fu);
    assert_int_equal(test_CopyrightCrc(0), 0x823871E3u);
    assert_int_equal(test_CopyrightCrc(1), 0x88DF1CD0u);
    free(image);
}

int main(void)
{
    const struct CMUnitTest exedata_tests[] = {
        cmocka_unit_test(test_exedata_Crc32_matches_the_standard_check_value),
        cmocka_unit_test(test_exedata_CheckImage_rejects_null_size_and_checksum),
        cmocka_unit_test(test_exedata_VaToOffset_maps_inside_the_section),
        cmocka_unit_test(test_exedata_VaToOffset_rejects_ranges_outside_the_section),
        cmocka_unit_test(test_exedata_VaToOffset_rejects_damaged_headers),
        cmocka_unit_test(test_exedata_SheetSize_gives_the_executable_sizes),
        cmocka_unit_test_setup(test_exedata_Extract_fills_every_target, test_ResetTargets),
        cmocka_unit_test_setup(test_exedata_Extract_truncated_file_leaves_targets, test_ResetTargets),
        cmocka_unit_test_setup(test_exedata_Extract_text_without_end_is_layout_error, test_ResetTargets),
        cmocka_unit_test_setup(test_exedata_Extract_text_running_to_file_end_is_layout_error, test_ResetTargets),
        cmocka_unit_test_setup(test_exedata_Extract_line_pointer_outside_is_layout_error, test_ResetTargets),
        cmocka_unit_test_setup(test_exedata_Extract_sheet_without_magic_is_layout_error, test_ResetTargets),
        cmocka_unit_test_setup(test_exedata_Extract_rejects_bad_targets, test_ResetTargets),
        cmocka_unit_test(test_exedata_BuildPlaceholderSheet_is_a_valid_sheet_of_128_frames),
        cmocka_unit_test(test_exedata_BuildPlaceholderSheet_rejects_small_buffers),
        cmocka_unit_test_setup(test_exedata_LoadPlaceholders_fills_every_target, test_ResetTargets),
        cmocka_unit_test(test_exedata_ResultText_names_every_result),
        cmocka_unit_test_setup(test_exedata_game_executable_extracts, test_ResetTargets),
    };

    return cmocka_run_group_tests(exedata_tests, NULL, NULL);
}
