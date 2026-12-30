/**
 * @file test_level_files.c
 * @brief Unit tests of the level loader: world_LoadHeightMap_4D7DD9 reads the map, the texture table and the textures
 *        of a level from DATA.DAT.
 *
 * The sources are built here on their own. The renderer and the other modules of the game are replaced:
 * hal_CreateMaterial_5698B0 of this program keeps what it is given. A level the game cannot go on without ends the
 * program. The files are those of level_data.h; what the check of the files finds is tested in test_level_check.
 */

#include <windows.h>

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "gsys_test_abort.h"
#include "gsys_test_session.h"
#include "level_data.h"

#include "gsys/log.h"
#include "gsys/memory.h"
#include "hal/material.h"
#include "world/world.h"

#define TEST_MATERIAL 100
#define TEST_MAX_RECORDS 8
#define TEST_NODE_SIZE 12
#define TEST_NODE_BUDGET 20
#define TEST_FULL_SIZE (-1)
#define TEST_NO_FILE (-2)

extern struct world_HMapBufferHeader *world_HMapBuffer_703F40;

/* The rest of the game */

int game_levelId_704264;
uint8_t game_CutsceneActive_7041CF;
int game_DataResourceId_7051F0;
int game_ThreadIndex_704FF0;
uint32_t viewport_StateFlags_70512C;
uint8_t viewport_States_705000[300];

static int g_coverage;

int __cdecl tileLight_LightCoverage2x2_4D2BA7(struct world_HMapLightEntry *coverageEntry, int commitPass);
void __cdecl tileCache_Init_4CF5E0(int maxTiles);
void __cdecl tileCache_PreShutdown_4CF9A1(void);
void __cdecl tileCache_Shutdown_4CF964(void);
void __cdecl worldWater_LoadLevel_4D8E50(struct world_hmap *hmap, int cellCount);
void __cdecl worldWater_ResetAnimatedTextureCount_4D99BC(unsigned int textureCount);
unsigned int __cdecl worldWater_GetAnimatedTextureFrames_4D9CEB(int index,
                                                                struct world_HMapTCacheEntry **outFrameTable);
void *__cdecl l3d_LoadLevelData_4CAB56(const char *path);
void __cdecl game_GetLevelClearColor_46CA04(struct hal_color_rgba *color);
void __cdecl world_BuildCellMicroStencils_4D72E8(void);
uint16_t __cdecl craftFx_LoadMaterialFromPath_414850(char *path);
char __fastcall hal_SetClearColor_56EA70(char r, char g, char b);
char __fastcall hal_SetFogEnabled_56EA60(uint8_t enabled);

int __cdecl tileLight_LightCoverage2x2_4D2BA7(struct world_HMapLightEntry *coverageEntry, int commitPass)
{
    (void)coverageEntry;
    (void)commitPass;
    return g_coverage;
}

int __cdecl world_GetBaseMapNodeBudget_46CB62(void)
{
    return TEST_NODE_BUDGET;
}

unsigned int __cdecl worldWater_GetAnimatedTextureFrames_4D9CEB(int index, struct world_HMapTCacheEntry **outFrameTable)
{
    (void)index;
    (void)outFrameTable;
    return 0;
}

/* Not called by the functions under test. */

void __cdecl tileCache_Init_4CF5E0(int maxTiles)
{
    (void)maxTiles;
}

void __cdecl tileCache_PreShutdown_4CF9A1(void)
{
}

void __cdecl tileCache_Shutdown_4CF964(void)
{
}

void __cdecl worldWater_LoadLevel_4D8E50(struct world_hmap *hmap, int cellCount)
{
    (void)hmap;
    (void)cellCount;
}

void __cdecl worldWater_ResetAnimatedTextureCount_4D99BC(unsigned int textureCount)
{
    (void)textureCount;
}

void *__cdecl l3d_LoadLevelData_4CAB56(const char *path)
{
    (void)path;
    return NULL;
}

void __cdecl game_GetLevelClearColor_46CA04(struct hal_color_rgba *color)
{
    (void)color;
}

void __cdecl world_BuildCellMicroStencils_4D72E8(void)
{
}

uint16_t __cdecl craftFx_LoadMaterialFromPath_414850(char *path)
{
    (void)path;
    return 0;
}

char __fastcall hal_SetClearColor_56EA70(char r, char g, char b)
{
    (void)r;
    (void)g;
    (void)b;
    return 1;
}

char __fastcall hal_SetFogEnabled_56EA60(uint8_t enabled)
{
    (void)enabled;
    return 1;
}

/* The renderer */

struct test_record
{
    char name[16];
    uint8_t pixel;
    uint8_t last_byte;
};

static struct test_record g_records[TEST_MAX_RECORDS];
static int g_record_count;

int16_t __fastcall hal_CreateMaterial_5698B0(struct hal_material *material, struct hal_tex_info *texInfo,
                                             char useDefaults)
{
    struct test_record *record = &g_records[g_record_count % TEST_MAX_RECORDS];
    const uint8_t *pixels = (const uint8_t *)texInfo->data;

    (void)useDefaults;
    snprintf(record->name, sizeof(record->name), "%s", material->name);
    record->pixel = pixels[0];
    record->last_byte = pixels[LEVEL_TEXTURE_SIZE - 1];
    return (int16_t)(TEST_MATERIAL + g_record_count++);
}

/* Files */

static struct test_gsys_archive g_archive;
static int g_free_memory;
static int g_offsets[3];
static char g_log[4096];

static void keep_log(const char *text)
{
    size_t used = strlen(g_log);

    snprintf(g_log + used, sizeof(g_log) - used, "%s", text);
}

static const struct
{
    const char *folder;
    const char *name;
    const uint8_t *data;
    int size;
} level_files[3] = {
    {"lv_1", "hmp", hmp, HMP_SIZE},
    {NULL, "lv_1_TEX", level_tex, LEVEL_TEX_SIZE},
    {NULL, "lv_1_TEXT", level_text, LEVEL_TEXT_SIZE},
};

/* Starts the resource manager on an archive with the three files. The file `cut` has only its first `size` bytes. */
static void start_with_level(int cut, int size)
{
    static struct test_gsys_package package;
    struct gsys_resource_entry *folder;

    test_gsys_StopManager();
    test_gsys_InitPackage(&package);

    for (int i = 0; i < 3; ++i)
    {
        int length = i == cut && size != TEST_FULL_SIZE ? size : level_files[i].size;

        if (length == TEST_NO_FILE)
        {
            continue;
        }

        folder = level_files[i].folder != NULL ? test_gsys_OpenDirectory(&package, level_files[i].folder) : NULL;
        g_offsets[i] = test_gsys_AddFile(&package, level_files[i].name, level_files[i].data, length)->data_offset;

        if (folder != NULL)
        {
            test_gsys_CloseDirectory(&package, folder);
        }
    }

    test_gsys_AddFile(&package, "other", "abcd", 4);
    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "data", &package);
    assert_true(test_gsys_WriteArchive(&g_archive));
    assert_true(test_gsys_StartManager());
    game_DataResourceId_7051F0 = gsys_RegisterResource_586B90("data");
    assert_int_equal(game_DataResourceId_7051F0, 0);
    g_free_memory = gsys_GetCurrentFreeMemory_584B00();
    g_record_count = 0;
    g_log[0] = '\0';
}

static void load_level(void)
{
    world_LoadHeightMap_4D7DD9(0, "lv_1");
}

/* The program ends because of this file of the level: the log names it and the reason. */
static void assert_ends_for_file(int file, const char *reason)
{
    static const char *const paths[] = {"lv_1/hmp", "lv_1_TEX", "lv_1_TEXT"};
    char line[64];

    assert_true(test_gsys_EndsTheProgram(load_level));
    snprintf(line, sizeof(line), "gsys_LoadFile(): \"%s\": %s!", paths[file], reason);
    assert_non_null(strstr(g_log, line));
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

static int level_setup(void **state)
{
    (void)state;
    test_gsys_UnlockData();
    build_level();
    g_coverage = 5;
    return 0;
}

/* Tests */

static void test_level_is_loaded(void **state)
{
    const uint16_t *entries;
    int kept = HMP_SIZE + LEVEL_TEX_SIZE + 2 * 16 + TEST_NODE_SIZE * (TEST_NODE_BUDGET + 5);
    int handle;

    (void)state;
    start_with_level(0, TEST_FULL_SIZE);
    load_level();
    assert_int_equal(world_hmap_703FA0.gridWidth, 4);
    assert_int_equal(world_hmap_703FA0.gridHeight, 4);
    assert_ptr_equal(world_hmap_703FA0.cells, (char *)world_HMapBuffer_703F40 + HMP_CELLS);
    assert_ptr_equal(world_hmap_703FA0.dirLights[0], (char *)world_HMapBuffer_703F40 + HMP_LIGHT0);
    assert_null(world_hmap_703FA0.dirLights[1]);

    /* The words of the flat cell 0 get the bit for it. */
    assert_int_equal(world_hmap_703FA0.words[0], 0x8000);
    assert_int_equal(world_hmap_703FA0.words[1], 1);
    assert_int_equal(world_hmap_703FA0.words[2], 2);
    assert_int_equal(world_hmap_703FA0.omap[15], 0xFFFF);

    /* The table asks for the textures 1 and 0, in this order. */
    entries = (const uint16_t *)world_hmap_703FA0.tcache;
    assert_int_equal(g_record_count, 2);
    assert_string_equal(g_records[0].name, "pcworld1");
    assert_int_equal(g_records[0].pixel, 2);
    assert_int_equal(g_records[0].last_byte, 2);
    assert_string_equal(g_records[1].name, "pcworld0");
    assert_int_equal(g_records[1].pixel, 1);
    assert_int_equal(entries[1], TEST_MATERIAL);
    assert_int_equal(entries[3], TEST_MATERIAL + 1);

    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), g_free_memory - kept);
    handle = gsys_LoadResource_586E60(game_ThreadIndex_704FF0, NULL, 0, "other", 0);
    assert_int_equal(handle, 0);
    gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, handle);
}

/* The engine reports only the first failure of a program, so this test comes first. */
static void test_level_missing_files(void **state)
{
    (void)state;

    for (int i = 0; i < 3; ++i)
    {
        start_with_level(i, TEST_NO_FILE);
        assert_ends_for_file(i, "not found");

        if (i == 0)
        {
            assert_non_null(strstr(g_log, "[assert] \"lv_1/hmp\": not found"));
        }
    }
}

static void test_level_empty_files(void **state)
{
    (void)state;

    for (int i = 0; i < 3; ++i)
    {
        start_with_level(i, 0);
        assert_ends_for_file(i, "empty");
    }
}

static void test_level_unreadable_files(void **state)
{
    (void)state;

    for (int i = 0; i < 3; ++i)
    {
        start_with_level(0, TEST_FULL_SIZE);
        assert_true(test_gsys_LockData(g_archive.dictionary[0].data_offset + g_offsets[i], level_files[i].size));
        assert_ends_for_file(i, "cannot be read");
        test_gsys_UnlockData();
    }
}

static void test_level_cut_map(void **state)
{
    (void)state;
    start_with_level(0, HMP_CELLS_END - 1);
    assert_true(test_gsys_EndsTheProgram(load_level));
    start_with_level(0, 20);
    assert_true(test_gsys_EndsTheProgram(load_level));
}

static void test_level_cut_texture_table(void **state)
{
    (void)state;
    start_with_level(1, 4 * LEVEL_TEXTURES - 1);
    assert_true(test_gsys_EndsTheProgram(load_level));
}

static void test_level_cut_textures(void **state)
{
    (void)state;
    start_with_level(2, LEVEL_TEXT_SIZE - 1);
    assert_true(test_gsys_EndsTheProgram(load_level));
}

static void test_level_texture_number_too_large(void **state)
{
    (void)state;
    put16(level_tex, 0, LEVEL_TEXTURES);
    start_with_level(0, TEST_FULL_SIZE);
    assert_true(test_gsys_EndsTheProgram(load_level));
    put16(level_tex, 0, 0x3FFF);
    start_with_level(0, TEST_FULL_SIZE);
    assert_true(test_gsys_EndsTheProgram(load_level));
}

static void test_level_word_past_the_cells(void **state)
{
    (void)state;
    put16(hmp, HMP_WORDS, 0x1FFF);
    start_with_level(0, TEST_FULL_SIZE);
    assert_true(test_gsys_EndsTheProgram(load_level));
}

/* The game marks a node with bit 15 of its index. */
static void test_level_lights_cover_too_many_cells(void **state)
{
    (void)state;
    g_coverage = 0x7FFF - TEST_NODE_BUDGET;
    start_with_level(0, TEST_FULL_SIZE);
    assert_false(test_gsys_EndsTheProgram(load_level));
    ++g_coverage;
    start_with_level(0, TEST_FULL_SIZE);
    assert_true(test_gsys_EndsTheProgram(load_level));

    /* The number of nodes would overflow and be negative. */
    g_coverage = INT_MAX;
    start_with_level(0, TEST_FULL_SIZE);
    assert_true(test_gsys_EndsTheProgram(load_level));
}

/* The game ends at each point where it takes memory: 4 blocks that stay and 2 for the textures. */
static void test_level_without_memory(void **state)
{
    static const int map = HMP_SIZE;
    static const int omap = HMP_SIZE + 2 * 16;
    static const int table = HMP_SIZE + 2 * 16 + LEVEL_TEX_SIZE;
    const int available[] = {map - 1, omap - 1, table - 1, table + 599, table + 600 + LEVEL_TEXT_SIZE - 1};

    (void)state;
    g_coverage = 1000;

    for (size_t i = 0; i < sizeof(available) / sizeof(available[0]) + 1; ++i)
    {
        int left = i < sizeof(available) / sizeof(available[0]) ? available[i] : table + 600 + LEVEL_TEXT_SIZE + 1;
        void *rest;

        start_with_level(0, TEST_FULL_SIZE);
        rest = gsys_Malloc_5846F0((unsigned int)(gsys_GetCurrentFreeMemory_584B00() - left), 0);
        assert_non_null(rest);
        assert_true(test_gsys_EndsTheProgram(load_level));
        gsys_free_584960(rest);
    }
}

#define TEST_LEVEL(test) cmocka_unit_test_setup(test, level_setup)

int main(void)
{
    const struct CMUnitTest level_files_tests[] = {
        TEST_LEVEL(test_level_missing_files),
        TEST_LEVEL(test_level_is_loaded),
        TEST_LEVEL(test_level_empty_files),
        TEST_LEVEL(test_level_unreadable_files),
        TEST_LEVEL(test_level_cut_map),
        TEST_LEVEL(test_level_cut_texture_table),
        TEST_LEVEL(test_level_cut_textures),
        TEST_LEVEL(test_level_texture_number_too_large),
        TEST_LEVEL(test_level_word_past_the_cells),
        TEST_LEVEL(test_level_lights_cover_too_many_cells),
        TEST_LEVEL(test_level_without_memory),
    };

    return cmocka_run_group_tests(level_files_tests, group_setup, group_teardown);
}
