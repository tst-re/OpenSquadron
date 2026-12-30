/**
 * @file test_object_files.c
 * @brief Unit tests of the model loader: object_LoadModel_46FA6C reads the two files of a model from DATA.DAT.
 *
 * The sources of the object module are built here on their own. The renderer is replaced: hal_CreateMaterial_5698B0 of
 * this program keeps what it is given. The files are those of model_data.h; what the checks of the files find is tested
 * in test_object_model.
 */

#include <windows.h>

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdio.h>
#include <string.h>

#include "gsys_test_abort.h"
#include "gsys_test_session.h"
#include "model_data.h"

#include "downscale/downscale.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "hal/command.h"
#include "hal/material.h"
#include "object/object.h"

#define TEST_MATERIAL 100
#define TEST_FULL_SIZE (-1)
#define TEST_NO_FILE (-2)
#define TEST_KOELSCH_PACKAGE 1

/* The rest of the game */

int16_t game_opkgType_704FF4;
int game_DataResourceId_7051F0;
int game_ThreadIndex_704FF0;
int render_FrameCounter_704FE4;
unsigned __int8 game_CutsceneActive_7041CF;

char __cdecl downscale_HalveRGB24_469130(struct hal_tex_info *ti)
{
    (void)ti;
    return 0;
}

char __fastcall hal_CacheObject_56B4B0(struct hal_object *object, struct math_matrix4x3 *worldMatrix,
                                       struct hal_scene_view *view)
{
    (void)object;
    (void)worldMatrix;
    (void)view;
    return 1;
}

char __fastcall hal_UncacheObject_56E970(struct hal_object *object)
{
    (void)object;
    return 1;
}

/* The renderer */

static int g_material_count;
static char g_texture_name[17];

int16_t __fastcall hal_CreateMaterial_5698B0(struct hal_material *material, struct hal_tex_info *texInfo,
                                             char useDefaults)
{
    (void)material;
    (void)useDefaults;

    if (texInfo != NULL)
    {
        snprintf(g_texture_name, sizeof(g_texture_name), "%s", (const char *)texInfo->name);
    }

    return (int16_t)(TEST_MATERIAL + g_material_count++);
}

/* Files */

static struct test_gsys_archive g_archive;
static int g_free_memory;
static int g_hmt_offset;
static int g_hob_offset;
static char g_log[4096];

static void keep_log(const char *text)
{
    size_t used = strlen(g_log);

    snprintf(g_log + used, sizeof(g_log) - used, "%s", text);
}

static int add_model_file(struct test_gsys_package *package, const char *name, const uint8_t *data, int full, int size)
{
    if (size == TEST_NO_FILE)
    {
        return 0;
    }

    return test_gsys_AddFile(package, name, data, size == TEST_FULL_SIZE ? full : size)->data_offset;
}

/*
 * Starts the resource manager on an archive with the files of the model `name`: the first bytes of hmt and hob. The
 * second package has the model when it is koelsch.
 */
static void start_with_model(const char *name, int hmt_size, int hob_size)
{
    static struct test_gsys_package packages[2];
    struct test_gsys_package *package = &packages[strcmp(name, "koelsch") == 0 ? TEST_KOELSCH_PACKAGE : 0];
    char file[32];

    test_gsys_StopManager();
    test_gsys_InitPackage(&packages[0]);
    test_gsys_InitPackage(&packages[1]);
    snprintf(file, sizeof(file), "%s_HMT", name);
    g_hmt_offset = add_model_file(package, file, hmt, HMT_SIZE, hmt_size);
    snprintf(file, sizeof(file), "%s_HOB", name);
    g_hob_offset = add_model_file(package, file, hob, HOB_SIZE, hob_size);
    test_gsys_AddFile(&packages[0], "other", "abcd", 4);
    test_gsys_AddFile(&packages[1], "other", "abcd", 4);
    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "data", &packages[0]);
    g_hmt_offset += g_archive.dictionary[0].data_offset;
    g_hob_offset += g_archive.dictionary[0].data_offset;
    test_gsys_AddPackage(&g_archive, "data2", &packages[1]);
    assert_true(test_gsys_WriteArchive(&g_archive));
    assert_true(test_gsys_StartManager());
    game_DataResourceId_7051F0 = gsys_RegisterResource_586B90("data");
    assert_int_equal(game_DataResourceId_7051F0, 0);
    assert_int_equal(gsys_RegisterResource_586B90("data2"), TEST_KOELSCH_PACKAGE);
    g_free_memory = gsys_GetCurrentFreeMemory_584B00();
    g_material_count = 0;
    g_log[0] = '\0';
}

/* The package is the one of before, and all handles and the memory are free, but for the bytes the model keeps. */
static void assert_nothing_is_left(int kept)
{
    int handle;

    assert_int_equal(game_DataResourceId_7051F0, 0);
    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), g_free_memory - kept);
    handle = gsys_LoadResource_586E60(game_ThreadIndex_704FF0, NULL, 0, "other", 0);
    assert_int_equal(handle, 0);
    gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, handle);
}

static void assert_not_loaded(const char *name, const char *logged)
{
    object_LoadModel_46FA6C(name, NULL, 0, 0);
    assert_false(object_HasModel_4705EB("ship"));
    assert_nothing_is_left(0);

    if (logged != NULL)
    {
        assert_non_null(strstr(g_log, logged));
    }
    else
    {
        assert_null(strstr(g_log, "object_LoadModel"));
    }
}

static int group_setup(void **state)
{
    (void)state;
    test_gsys_QuietAbort();

    if (!test_gsys_StartSession())
    {
        return -1;
    }

    game_ThreadIndex_704FF0 = test_gsys_Thread();
    object_InitDirectory_46F820();
    gsys_SetLogSink(keep_log);
    return 0;
}

static int group_teardown(void **state)
{
    (void)state;
    gsys_SetLogSink(NULL);
    test_gsys_StopSession();
    return 0;
}

static int model_setup(void **state)
{
    (void)state;
    game_opkgType_704FF4 = 0;
    build_hmt();
    build_hob();
    return 0;
}

static int model_teardown(void **state)
{
    (void)state;
    test_gsys_UnlockData();
    object_FreeAllModels_46F942();
    return 0;
}

/* Tests */

static void test_object_model_is_loaded(void **state)
{
    struct hob_object *ship;

    (void)state;
    start_with_model("ship", TEST_FULL_SIZE, TEST_FULL_SIZE);
    object_LoadModel_46FA6C("ship", NULL, 0, 0);
    assert_int_equal(g_material_count, 2);
    assert_string_equal(g_texture_name, "hull");
    ship = object_LookupSimpleModel_47136C("ship");
    assert_non_null(ship);
    assert_ptr_equal(ship->sceneRoot, (char *)ship - 8 + HOB_NODE);
    assert_nothing_is_left(HOB_SIZE);
}

static void test_object_koelsch_is_in_the_second_package(void **state)
{
    (void)state;
    start_with_model("koelsch", TEST_FULL_SIZE, TEST_FULL_SIZE);
    object_LoadModel_46FA6C("koelsch", NULL, 0, 0);
    assert_true(object_HasModel_4705EB("ship"));
    assert_nothing_is_left(HOB_SIZE);
}

static void test_object_variant_of_a_level(void **state)
{
    (void)state;
    game_opkgType_704FF4 = 2;

    /* The digit replaces the first character of the name; without such a file the plain name counts. */
    start_with_model("2hip", TEST_FULL_SIZE, TEST_FULL_SIZE);
    object_LoadModel_46FA6C("ship", NULL, 0, 0);
    assert_true(object_HasModel_4705EB("ship"));
    assert_nothing_is_left(HOB_SIZE);
    object_FreeAllModels_46F942();

    start_with_model("ship", TEST_FULL_SIZE, TEST_FULL_SIZE);
    object_LoadModel_46FA6C("ship", NULL, 0, 0);
    assert_true(object_HasModel_4705EB("ship"));
    assert_nothing_is_left(HOB_SIZE);
}

static void test_object_missing_hmt_is_no_error(void **state)
{
    (void)state;
    start_with_model("ship", TEST_NO_FILE, TEST_FULL_SIZE);
    assert_not_loaded("ship", NULL);
    start_with_model("koelsch", TEST_NO_FILE, TEST_FULL_SIZE);
    assert_not_loaded("koelsch", NULL);
}

static void test_object_missing_hob(void **state)
{
    (void)state;
    start_with_model("ship", TEST_FULL_SIZE, TEST_NO_FILE);
    assert_not_loaded("ship", "object_LoadModel(): \"ship_HOB\"");
    start_with_model("koelsch", TEST_FULL_SIZE, TEST_NO_FILE);
    assert_not_loaded("koelsch", "object_LoadModel(): \"koelsch_HOB\"");
}

static void test_object_empty_hmt(void **state)
{
    (void)state;
    start_with_model("ship", 0, TEST_FULL_SIZE);
    assert_not_loaded("ship", "object_LoadModel(): \"ship_HMT\"");
    start_with_model("koelsch", 0, TEST_FULL_SIZE);
    assert_not_loaded("koelsch", "object_LoadModel(): \"koelsch_HMT\"");
}

static void test_object_empty_hob(void **state)
{
    (void)state;
    start_with_model("ship", TEST_FULL_SIZE, 0);
    assert_not_loaded("ship", "object_LoadModel(): \"ship_HOB\"");
}

static void test_object_unreadable_hmt(void **state)
{
    (void)state;
    start_with_model("ship", TEST_FULL_SIZE, TEST_FULL_SIZE);
    assert_true(test_gsys_LockData(0, TEST_MAX_ARCHIVE));
    assert_not_loaded("ship", "object_LoadModel(): \"ship_HMT\" is not loaded: cannot be read");
}

static void test_object_unreadable_hob(void **state)
{
    (void)state;
    start_with_model("ship", TEST_FULL_SIZE, TEST_FULL_SIZE);
    assert_true(test_gsys_LockData(g_hob_offset, HOB_SIZE));
    assert_not_loaded("ship", "object_LoadModel(): \"ship_HOB\" is not loaded: cannot be read");
}

static void test_object_damaged_files(void **state)
{
    (void)state;
    start_with_model("ship", HMT_SIZE / 2, TEST_FULL_SIZE);
    assert_not_loaded("ship", "object_LoadModel(): \"ship_HMT\" is damaged");
    start_with_model("koelsch", HMT_SIZE / 2, TEST_FULL_SIZE);
    assert_not_loaded("koelsch", "object_LoadModel(): \"koelsch_HMT\" is damaged");
    start_with_model("ship", TEST_FULL_SIZE, HOB_SIZE / 2);
    assert_not_loaded("ship", "object_LoadModel(): \"ship_HOB\" is damaged");
    start_with_model("koelsch", TEST_FULL_SIZE, HOB_SIZE / 2);
    assert_not_loaded("koelsch", "object_LoadModel(): \"koelsch_HOB\" is damaged");
    start_with_model("ship", TEST_FULL_SIZE, 4);
    assert_not_loaded("ship", "object_LoadModel(): \"ship_HOB\" is damaged");
}

/* A model without materials has no HOB file to load. */
static void test_object_hmt_without_materials_is_freed(void **state)
{
    (void)state;
    put16(hmt, 0, 0);
    start_with_model("ship", TEST_FULL_SIZE, TEST_FULL_SIZE);
    assert_not_loaded("ship", NULL);
    put32(hmt, 4, 0);
    start_with_model("koelsch", TEST_FULL_SIZE, TEST_FULL_SIZE);
    assert_not_loaded("koelsch", NULL);
}

static void load_ship(void)
{
    object_LoadModel_46FA6C("ship", NULL, 0, 0);
}

/* The game ends when there is no memory for the HMT file, for the list of its materials, or for the HOB file. */
static void test_object_without_memory(void **state)
{
    static const int available[] = {HMT_SIZE - 1, HMT_SIZE + 1, HOB_SIZE - 1};

    (void)state;

    for (size_t i = 0; i < sizeof(available) / sizeof(available[0]); ++i)
    {
        void *rest;

        start_with_model("ship", TEST_FULL_SIZE, TEST_FULL_SIZE);
        rest = gsys_Malloc_5846F0((unsigned int)(gsys_GetCurrentFreeMemory_584B00() - available[i]), 0);
        assert_non_null(rest);
        assert_true(test_gsys_EndsTheProgram(load_ship));
        gsys_free_584960(rest);
    }
}

#define TEST_MODEL(test) cmocka_unit_test_setup_teardown(test, model_setup, model_teardown)

int main(void)
{
    const struct CMUnitTest object_files_tests[] = {
        TEST_MODEL(test_object_model_is_loaded),
        TEST_MODEL(test_object_koelsch_is_in_the_second_package),
        TEST_MODEL(test_object_variant_of_a_level),
        TEST_MODEL(test_object_missing_hmt_is_no_error),
        TEST_MODEL(test_object_missing_hob),
        TEST_MODEL(test_object_empty_hmt),
        TEST_MODEL(test_object_empty_hob),
        TEST_MODEL(test_object_unreadable_hmt),
        TEST_MODEL(test_object_unreadable_hob),
        TEST_MODEL(test_object_damaged_files),
        TEST_MODEL(test_object_hmt_without_materials_is_freed),
        TEST_MODEL(test_object_without_memory),
    };

    return cmocka_run_group_tests(object_files_tests, group_setup, group_teardown);
}
