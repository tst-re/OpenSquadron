/**
 * @file test_debug_font.c
 * @brief Unit tests of the debug font of hal: loading it from its package, and every way that can fail.
 *
 * hal_debug_font.c is built here on its own. hal_CreateMaterial_5698B0 of this program takes the place of the renderer
 * and keeps what it is given.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdbool.h>
#include <string.h>

#include "gsys_test_session.h"

#include "gsys/memory.h"
#include "hal/command.h"
#include "hal/debug_font.h"
#include "hal/material.h"
#include "internal/hal_command_internal.h"
#include "internal/hal_debug_font_internal.h"

#define TEST_FONT_WIDTH 168
#define TEST_FONT_HEIGHT 21
#define TEST_FONT_HEADER 60
#define TEST_FONT_SIZE (TEST_FONT_HEADER + TEST_FONT_WIDTH * TEST_FONT_HEIGHT / 2)
#define TEST_FONT_FORMAT 0
#define TEST_MATERIAL 7

static uint8_t g_font[TEST_FONT_SIZE];
static struct test_gsys_archive g_archive;
static int g_free_memory;

/* The rest of hal */

int16_t hal_DebugCursorX_73D7A6;
int16_t hal_DebugCursorY_73D7A8;
uintptr_t hal_CommandBlockEnd_7ACE80;
float hal_ObjectDepthNorm_743164;

static int g_materials;
static int g_material_result;
static int g_width;
static int g_height;
static bool g_pixels_are_right;

int16_t __fastcall hal_CreateMaterial_5698B0(struct hal_material *material, struct hal_tex_info *texInfo,
                                             char useDefaults)
{
    (void)material;
    (void)useDefaults;
    ++g_materials;
    g_width = texInfo->width;
    g_height = texInfo->height;
    g_pixels_are_right = memcmp(texInfo->data, g_font + TEST_FONT_HEADER, TEST_FONT_SIZE - TEST_FONT_HEADER) == 0;
    return (int16_t)g_material_result;
}

struct hal_command_block *hal_AllocCommandBlock_569E70(void);

struct hal_command_block *hal_AllocCommandBlock_569E70(void)
{
    return NULL;
}

void *__fastcall hal_EmitRenderMode_56A330(struct hal_cmd_rendermode *cmdPtr, unsigned int objectFlags,
                                           struct hal_scene_view *view)
{
    (void)objectFlags;
    (void)view;
    return cmdPtr;
}

void *__fastcall hal_EmitSetTexture_57C4E0(struct hal_cmd_material *cmdPtr, uint16_t materialIndex, char emitFlags)
{
    (void)materialIndex;
    (void)emitFlags;
    return cmdPtr;
}

void *__fastcall hal_EmitRenderSetup_57C590(struct hal_cmd_zbuffer *cmdPtr, int objectFlags, uint16_t materialIndex,
                                            char emitFlags)
{
    (void)objectFlags;
    (void)materialIndex;
    (void)emitFlags;
    return cmdPtr;
}

/* Setup */

static void set_word(int at, int value)
{
    g_font[at] = (uint8_t)value;
    g_font[at + 1] = (uint8_t)(value >> 8);
}

/* Writes an archive with the first bytes of the font as its file, or without the file when size is -1. */
static void write_font(const char *package_name, int size)
{
    static struct test_gsys_package package;

    test_gsys_StopManager();
    test_gsys_InitPackage(&package);

    if (size >= 0)
    {
        test_gsys_AddFile(&package, "dbg_font", g_font, size);
    }

    test_gsys_AddFile(&package, "other", "abcd", 4);
    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, package_name, &package);
    assert_true(test_gsys_WriteArchive(&g_archive));
    assert_true(test_gsys_StartManager());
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

static int font_setup(void **state)
{
    (void)state;
    test_gsys_UnlockData();

    for (int i = 0; i < TEST_FONT_SIZE; ++i)
    {
        g_font[i] = (uint8_t)(i * 7);
    }

    g_font[0] = TEST_FONT_FORMAT;
    set_word(4, TEST_FONT_WIDTH);
    set_word(6, TEST_FONT_HEIGHT);
    g_materials = 0;
    g_material_result = TEST_MATERIAL;
    hal_DebugFontReady_73D7A4 = 0;
    return 0;
}

/* All memory is free, and the package is no longer registered. */
static void assert_nothing_kept(void)
{
    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), g_free_memory);
    assert_int_equal(gsys_GetResourceType_587390(-1, "other"), GSYS_RESOURCE_TYPE_MISSING);
}

static void assert_not_ready(void)
{
    hal_InitDebugFont_56F650(test_gsys_Thread());
    test_gsys_UnlockData();
    assert_int_equal(hal_DebugFontReady_73D7A4, 0);
    hal_AppendDebugChar_56F570(1, 2, 'A');
    assert_int_equal(hal_DebugTextCount_73D7A0, 0);
    assert_nothing_kept();
}

/* Tests */

static void test_debug_font_is_loaded(void **state)
{
    (void)state;
    write_font("dbg_data", TEST_FONT_SIZE);
    hal_InitDebugFont_56F650(test_gsys_Thread());
    assert_int_equal(hal_DebugFontReady_73D7A4, 1);
    assert_int_equal(hal_DebugFontMaterial_73D7A2, TEST_MATERIAL);
    assert_int_equal(g_width, TEST_FONT_WIDTH);
    assert_int_equal(g_height, TEST_FONT_HEIGHT);
    assert_true(g_pixels_are_right);
    hal_AppendDebugChar_56F570(1, 2, 'A');
    assert_int_equal(hal_DebugTextCount_73D7A0, 1);
    assert_nothing_kept();
}

static void test_debug_font_without_package(void **state)
{
    (void)state;
    write_font("other_data", TEST_FONT_SIZE);
    assert_not_ready();
    assert_int_equal(g_materials, 0);
}

static void test_debug_font_without_file(void **state)
{
    (void)state;
    write_font("dbg_data", -1);
    assert_not_ready();
    assert_int_equal(g_materials, 0);
}

static void test_debug_font_read_error(void **state)
{
    (void)state;
    write_font("dbg_data", TEST_FONT_SIZE);
    /* The directory behind the files stays readable. */
    assert_true(test_gsys_LockData(TEST_PACKAGE_HEADER_SIZE + 16, TEST_FONT_SIZE));
    assert_not_ready();
    assert_int_equal(g_materials, 0);
}

static void test_debug_font_file_is_too_short(void **state)
{
    (void)state;
    write_font("dbg_data", TEST_FONT_SIZE - 1);
    assert_not_ready();
    write_font("dbg_data", TEST_FONT_HEADER);
    assert_not_ready();
    write_font("dbg_data", 5);
    assert_not_ready();
    assert_int_equal(g_materials, 0);
}

static void test_debug_font_size_does_not_fit(void **state)
{
    (void)state;

    /* Width and height. The number of pixels of the second one is more than an int can hold. */
    static const int sizes[][2] = {{0xFFFF, TEST_FONT_HEIGHT},
                                   {0xFFFF, 0xFFFF},
                                   {0, TEST_FONT_HEIGHT},
                                   {1, TEST_FONT_HEIGHT},
                                   {TEST_FONT_WIDTH, 1}};

    for (int i = 0; i < 5; ++i)
    {
        set_word(4, sizes[i][0]);
        set_word(6, sizes[i][1]);
        write_font("dbg_data", TEST_FONT_SIZE);
        assert_not_ready();
    }

    assert_int_equal(g_materials, 0);
}

static void test_debug_font_of_another_format(void **state)
{
    (void)state;
    g_font[0] = TEST_FONT_FORMAT + 1;
    write_font("dbg_data", TEST_FONT_SIZE);
    assert_not_ready();
    assert_int_equal(g_materials, 0);
}

static void test_debug_font_without_a_material(void **state)
{
    (void)state;
    g_material_result = -1;
    write_font("dbg_data", TEST_FONT_SIZE);
    assert_not_ready();
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup(test_debug_font_is_loaded, font_setup),
        cmocka_unit_test_setup(test_debug_font_without_package, font_setup),
        cmocka_unit_test_setup(test_debug_font_without_file, font_setup),
        cmocka_unit_test_setup(test_debug_font_read_error, font_setup),
        cmocka_unit_test_setup(test_debug_font_file_is_too_short, font_setup),
        cmocka_unit_test_setup(test_debug_font_size_does_not_fit, font_setup),
        cmocka_unit_test_setup(test_debug_font_of_another_format, font_setup),
        cmocka_unit_test_setup(test_debug_font_without_a_material, font_setup),
    };

    return cmocka_run_group_tests_name("debug_font", tests, group_setup, group_teardown);
}
