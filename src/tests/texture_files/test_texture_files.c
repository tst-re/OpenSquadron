/**
 * @file test_texture_files.c
 * @brief Unit tests of the code that loads textures, animations, fonts and palettes of the game from DATA.DAT.
 *
 * The sources are built here on their own. The renderer is replaced: hal_CreateMaterial_5698B0 and the texture upload of
 * this program keep what they are given. A file the game cannot go on without ends the program; the tests catch the
 * signal of abort().
 */

#include <windows.h>

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "gsys_test_abort.h"
#include "gsys_test_session.h"

#include "backdrop/backdrop.h"
#include "data/data.h"
#include "fonts/fonts.h"
#include "game/frontend.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/source.h"
#include "hal/material.h"
#include "hal/texture.h"
#include "halHelper/halHelper.h"
#include "message/message.h"
#include "object/object.h"
#include "shadows/shadows.h"
#include "texAnim/texAnim.h"
#include "weapons/weapons.h"

#define TEST_CHUNK_HEADER 56
#define TEST_INFO_SIZE 52
#define TEST_MATERIAL 100
#define TEST_MAX_RECORDS 64
#define TEST_FRAME_SIZE 32
#define TEST_FULL_SIZE (-1)
#define TEST_PALETTE_SIZE 1024

/* Format of the textures of add_chunk: 4 bits of intensity for each pixel. */
#define TEST_FORMAT 0x0004
#define TEST_SHADOWS 14

/* Font 4, subtitle8: 51 characters of 6 x 12 pixels, two pixels in a byte. */
#define TEST_FONT 4
#define TEST_FONT_SIZE (12 + 51 * 12 * 3)
#define TEST_FONT_SMALL_SIZE (12 + 51 * 12)
#define TEST_FONT_MEMORY (256 + 2 * 51 * 2 + 48 + 8 * 4 + 8 * 2)

extern struct font_definition *fonts_Definitions_5EF920[12];
extern void *weapons_LightsPalette_704070;
extern uint16_t shadows_MaterialByClass_704CA0[TEST_SHADOWS];
uint16_t __cdecl craftFx_LoadMaterialFromPath_414850(char *path);

/* The rest of the game */

struct viewport_state;

int game_ThreadIndex_704FF0;
int game_DataResourceId_7051F0;
unsigned char game_CutsceneActive_7041CF;
char backdrop_NextId_646220;
float mission_TieLaserTurnRate_70406C;
uint8_t l3d_PrecacheModeFlag_7041E0;
uint32_t render_FrameCounter_704FE4;
uint16_t message_GroupIds_7071A0[32];
uint8_t viewport_States_705000[300];

struct object_mesh_dir_entry *__cdecl object_LookupMeshByName_471CFC(struct object_instance_hdr *instance,
                                                                     const char *name)
{
    (void)instance;
    (void)name;
    return NULL;
}

void __cdecl object_RemapFaceMaterials_471DCC(struct hob_meshdef0 *mesh, uint16_t matchMatIdx, uint16_t newMatIdx)
{
    (void)mesh;
    (void)matchMatIdx;
    (void)newMatIdx;
}

void __cdecl object_LoadModel_46FA6C(const char *path, float *tint, uint16_t lodFlags, int meshFlagsOrMask)
{
    (void)path;
    (void)tint;
    (void)lodFlags;
    (void)meshFlagsOrMask;
}

struct hob_object *__cdecl object_LookupSimpleModel_47136C(const char *name)
{
    static struct hob_meshdef0 mesh;
    static struct hob_node node;
    static struct hob_object model;

    (void)name;
    node.meshdef0 = &mesh;
    model.sceneRoot = &node;
    return &model;
}

struct message_object *__cdecl message_GetById_46E422(uint16_t id)
{
    (void)id;
    return NULL;
}

math_pose *__cdecl message_GetPositionById_46E438(uint16_t id)
{
    (void)id;
    return NULL;
}

uint16_t __cdecl message_AddToGroupSorted_46D459(uint16_t groupId, struct message_object *message)
{
    (void)groupId;
    (void)message;
    return 0;
}

void __cdecl message_DestroyObject_46E051(uint16_t msgId)
{
    (void)msgId;
}

void __cdecl explosions_Init_4C38CA(void);
void __cdecl wpnMissile_InitChannelPool_4C81CD(void);
int16_t layers_Insert_43A665(struct layers_pool *pool, struct layer *layer, uint8_t priority);

void __cdecl explosions_Init_4C38CA(void)
{
}

void __cdecl wpnMissile_InitChannelPool_4C81CD(void)
{
}

int16_t layers_Insert_43A665(struct layers_pool *pool, struct layer *layer, uint8_t priority)
{
    (void)pool;
    (void)layer;
    (void)priority;
    return 0;
}

/* The renderer */

struct test_record
{
    char name[16];
    char texture_name[16];
    int width;
    int height;
    uint16_t format;
    char use_defaults;
    int levels;
    uint8_t pixel;
    uint8_t small_pixel;
};

static struct test_record g_records[TEST_MAX_RECORDS];
static int g_frame_size;
static uint16_t g_material_format;
static int g_record_count;

int16_t __fastcall hal_CreateMaterial_5698B0(struct hal_material *material, struct hal_tex_info *texInfo,
                                             char useDefaults)
{
    struct test_record *record = &g_records[g_record_count % TEST_MAX_RECORDS];

    snprintf(record->name, sizeof(record->name), "%s", material->name);
    snprintf(record->texture_name, sizeof(record->texture_name), "%s", (const char *)texInfo->name);
    record->width = texInfo->width;
    record->height = texInfo->height;
    record->format = (uint16_t)texInfo->texture_format.formatWord;
    record->use_defaults = useDefaults;
    record->levels = texInfo->texture_format.level;
    record->pixel = *(const uint8_t *)texInfo->data;
    record->small_pixel = record->levels > 1 ? **((uint8_t **)&texInfo->data + 1) : 0;
    return (int16_t)(TEST_MATERIAL + g_record_count++);
}

uint16_t __fastcall hal_FindMaterialByName_569B00(const char *name)
{
    return strcmp(name, "animated") == 0 ? 5 : 0xFFFF;
}

char __fastcall hal_BeginTextureUpload_569B90(uint16_t materialIndex, struct hal_texture_update_state *state)
{
    memset(state, 0, sizeof(*state));
    state->matIdx = materialIndex;
    state->byteSize = g_frame_size;
    state->formatFlags = g_material_format;
    return 1;
}

/* The material of the animations has the size of the textures of add_list. */
char __fastcall hal_GetTextureDimensions_569880(uint16_t materialId, uint16_t *outWidth, uint16_t *outHeight)
{
    (void)materialId;
    *outWidth = 8;
    *outHeight = 4;
    return 1;
}

char __fastcall hal_ConvertAndUploadTexture_569BE0(struct hal_texture_update_state *state, char **destBuf,
                                                   char **srcData, char *paletteData)
{
    (void)paletteData;
    memset(*destBuf, srcData[0][0], (size_t)state->byteSize);
    return 1;
}

char __fastcall hal_UploadTextureData_569D80(struct hal_texture_update_state *state, char *data)
{
    (void)state;
    (void)data;
    return 1;
}

int16_t __fastcall hal_GetTexturePaletteSlot_569DE0(uint16_t materialIndex)
{
    (void)materialIndex;
    return -1;
}

char __fastcall hal_CyclePaletteRange_569B50(uint16_t paletteSlot, uint8_t firstEntry, uint16_t entryCount,
                                             int16_t direction)
{
    (void)paletteSlot;
    (void)firstEntry;
    (void)entryCount;
    (void)direction;
    return 1;
}

/* Files */

static uint8_t g_file[TEST_MAX_PAYLOAD];
static int g_file_size;
static struct test_gsys_archive g_archive;
static int g_free_memory;

static void put_dword(int at, uint32_t value)
{
    memcpy(g_file + at, &value, sizeof(value));
}

static void put_word(int at, int value)
{
    g_file[at] = (uint8_t)value;
    g_file[at + 1] = (uint8_t)(value >> 8);
}

/*
 * Appends a texture of 4 bits for each pixel to g_file, as the files of the game have it: the size of what follows, the
 * texture info, the pixels, the name. The rows have the values first_row, first_row + 1 and so on.
 */
static int add_chunk(int width, int height, int first_row, const char *name)
{
    int at = (g_file_size + 3) & ~3;
    int row_size = (width + 1) / 2;
    int pixels = at + TEST_CHUNK_HEADER;
    int name_at = pixels + row_size * height;

    memset(g_file + at, 0, TEST_CHUNK_HEADER);
    put_dword(at, (uint32_t)(TEST_INFO_SIZE + row_size * height + (int)strlen(name) + 1));
    put_dword(at + 4, TEST_INFO_SIZE);
    put_dword(at + 4 + 0x24, (uint32_t)(TEST_INFO_SIZE + row_size * height));
    put_word(at + 4 + 0x28, width);
    put_word(at + 4 + 0x2A, height);
    g_file[at + 4 + 0x2C] = 1;
    put_word(at + 4 + 0x2E, TEST_FORMAT);

    for (int row = 0; row < height; ++row)
    {
        memset(g_file + pixels + row * row_size, first_row + row, (size_t)row_size);
    }

    memcpy(g_file + name_at, name, strlen(name) + 1);
    g_file_size = name_at + (int)strlen(name) + 1;
    return at;
}

/* Pads g_file, as the tools of the game did after most textures. */
static void add_padding(void)
{
    while (g_file_size % 4 != 0)
    {
        g_file[g_file_size++] = 0;
    }
}

/*
 * Starts the resource manager on an archive with one file: the first bytes of g_file. No file when path is NULL. The
 * path is a name, or a folder and a name. The other files are those the weapons need as well.
 */
static void start_with_file(const char *path, int size)
{
    static struct test_gsys_package package;
    static struct test_gsys_package other_package;
    struct gsys_resource_entry *folder = NULL;
    const char *slash;

    test_gsys_StopManager();
    test_gsys_InitPackage(&package);
    test_gsys_InitPackage(&other_package);
    test_gsys_AddFile(&package, "weapon_info", "abcd", 4);

    if (path != NULL)
    {
        char name[32];

        slash = strchr(path, '/');

        if (slash != NULL)
        {
            snprintf(name, sizeof(name), "%.*s", (int)(slash - path), path);
            folder = test_gsys_OpenDirectory(&package, name);
            path = slash + 1;
        }

        size = size == TEST_FULL_SIZE ? g_file_size : size;
        test_gsys_AddFile(strcmp(path, "koelsch_HMT") == 0 ? &other_package : &package, path, g_file, size);

        if (folder != NULL)
        {
            test_gsys_CloseDirectory(&package, folder);
        }
    }

    test_gsys_AddFile(&other_package, "other", "abcd", 4);
    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "data", &package);
    test_gsys_AddPackage(&g_archive, "data2", &other_package);
    assert_true(test_gsys_WriteArchive(&g_archive));
    assert_true(test_gsys_StartManager());
    game_DataResourceId_7051F0 = gsys_RegisterResource_586B90("data");
    assert_int_equal(game_DataResourceId_7051F0, 0);
    assert_int_equal(gsys_RegisterResource_586B90("data2"), 1);
    g_free_memory = gsys_GetCurrentFreeMemory_584B00();
}

/* Everything the loader took is free again, but for the bytes it keeps. */
static void assert_nothing_is_left(int kept)
{
    int handle;

    assert_int_equal(gsys_GetCurrentFreeMemory_584B00(), g_free_memory - kept);
    handle = gsys_LoadResource_586E60(game_ThreadIndex_704FF0, NULL, 0, "weapon_info", 0);
    assert_int_equal(handle, 0);
    gsys_UnloadResource_5872D0(game_ThreadIndex_704FF0, handle);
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
    return 0;
}

static int group_teardown(void **state)
{
    (void)state;
    test_gsys_StopSession();
    return 0;
}

static int files_setup(void **state)
{
    (void)state;
    test_gsys_UnlockData();
    memset(g_file, 0, sizeof(g_file));
    memset(g_records, 0, sizeof(g_records));
    g_file_size = 0;
    g_record_count = 0;
    g_frame_size = TEST_FRAME_SIZE;
    g_material_format = TEST_FORMAT | 0x0300;
    return 0;
}

/*
 * The failures that every loader shares: g_file is there and is good. The memory of a load that ended the program stays
 * taken; the next test counts from there.
 */
static void assert_failures_end_the_program(const char *path, void (*load)(void))
{
    void *rest;

    start_with_file(NULL, 0);
    assert_true(test_gsys_EndsTheProgram(load));
    start_with_file(path, 0);
    assert_true(test_gsys_EndsTheProgram(load));

    start_with_file(path, TEST_FULL_SIZE);
    assert_true(test_gsys_LockData(0, TEST_MAX_ARCHIVE));
    assert_true(test_gsys_EndsTheProgram(load));
    test_gsys_UnlockData();

    rest = gsys_Malloc_5846F0((unsigned int)(gsys_GetCurrentFreeMemory_584B00() - g_file_size + 1), 0);
    assert_non_null(rest);
    assert_true(test_gsys_EndsTheProgram(load));
    gsys_free_584960(rest);
}

/* craftFx_LoadMaterialFromPath_414850 */

static void load_glow(void)
{
    craftFx_LoadMaterialFromPath_414850("ref_TM");
}

static void test_glow_material_is_loaded(void **state)
{
    (void)state;
    add_chunk(32, 16, 40, "ref");
    start_with_file("ref_TM", TEST_FULL_SIZE);
    assert_int_equal(craftFx_LoadMaterialFromPath_414850("ref_TM"), TEST_MATERIAL);
    assert_int_equal(g_record_count, 1);
    assert_string_equal(g_records[0].name, "");
    assert_string_equal(g_records[0].texture_name, "ref");
    assert_int_equal(g_records[0].width, 32);
    assert_int_equal(g_records[0].height, 16);
    assert_int_equal(g_records[0].format, TEST_FORMAT | 0x300);
    assert_int_equal(g_records[0].use_defaults, 1);
    assert_int_equal(g_records[0].pixel, 40);
    assert_nothing_is_left(0);
}

static void test_glow_material_failures(void **state)
{
    (void)state;
    add_chunk(32, 16, 40, "ref");
    assert_failures_end_the_program("ref_TM", load_glow);
    start_with_file("ref_TM", g_file_size - 1);
    assert_true(test_gsys_EndsTheProgram(load_glow));
    start_with_file("ref_TM", 40);
    assert_true(test_gsys_EndsTheProgram(load_glow));
}

/* halHelper_LoadAsMaterial_46C343 */

static void load_single(void)
{
    halHelper_LoadAsMaterial_46C343("single", NULL, 0);
}

static void test_single_material(void **state)
{
    (void)state;
    add_chunk(8, 8, 9, "embedded");
    start_with_file("single", TEST_FULL_SIZE);
    assert_int_equal(halHelper_LoadAsMaterial_46C343("single", NULL, 0x2000), TEST_MATERIAL);
    assert_int_equal(halHelper_LoadAsMaterial_46C343("single", "given", 0), TEST_MATERIAL + 1);
    assert_string_equal(g_records[0].name, "embedded");
    assert_int_equal(g_records[0].format, TEST_FORMAT | 0x2000);
    assert_string_equal(g_records[1].name, "given");
    assert_string_equal(g_records[1].texture_name, "given");
    assert_nothing_is_left(0);
    assert_failures_end_the_program("single", load_single);
}

static void test_single_material_cut(void **state)
{
    (void)state;
    add_chunk(8, 8, 9, "embedded");
    start_with_file("single", g_file_size - 1);
    assert_true(test_gsys_EndsTheProgram(load_single));
}

/* halHelper_LoadMaterialList_46C416 */

static uint16_t g_list[8];

static void load_list(void)
{
    halHelper_LoadMaterialList_46C416("list", "tex", g_list, 0, 0, 1, 8);
}

static void add_list(int count)
{
    for (int i = 0; i < count; ++i)
    {
        add_padding();
        add_chunk(8, 4, 10 * i, "file name");
    }
}

static void test_list_of_materials(void **state)
{
    (void)state;

    /* With and without padding behind the last texture. */
    for (int padded = 0; padded < 2; ++padded)
    {
        for (int count = 1; count <= 4; ++count)
        {
            uint16_t *materials;

            files_setup(NULL);
            add_list(count);

            if (padded)
            {
                add_padding();
            }

            start_with_file("list", TEST_FULL_SIZE);
            materials = halHelper_LoadMaterialList_46C416("list", NULL, NULL, 0x4000, 0, 1, 0);
            assert_int_equal(g_record_count, count);
            assert_int_equal(materials[count], 0xFFFF);

            for (int i = 0; i < count; ++i)
            {
                assert_int_equal(materials[i], TEST_MATERIAL + i);
                assert_string_equal(g_records[i].name, "file name");
                assert_int_equal(g_records[i].pixel, 10 * i);
                assert_int_equal(g_records[i].format, TEST_FORMAT | 0x4000);
            }

            assert_nothing_is_left(2 * count + 2);
            gsys_free_584960(materials);
        }
    }
}

static void test_list_in_groups_and_names(void **state)
{
    (void)state;
    memset(g_list, 0x55, sizeof(g_list));
    add_list(5);
    start_with_file("list", TEST_FULL_SIZE);
    assert_ptr_equal(halHelper_LoadMaterialList_46C416("list", "tex", g_list, 0, 2, 5, 8), g_list);
    assert_int_equal(g_record_count, 3);
    assert_string_equal(g_records[1].name, "tex2");
    assert_string_equal(g_records[1].texture_name, "tex2");
    assert_int_equal(g_list[0], TEST_MATERIAL);
    assert_int_equal(g_list[1], TEST_MATERIAL);
    assert_int_equal(g_list[2], TEST_MATERIAL + 1);
    assert_int_equal(g_list[3], TEST_MATERIAL + 1);
    assert_int_equal(g_list[4], TEST_MATERIAL + 2);
    assert_int_equal(g_list[5], 0x5555);
    assert_nothing_is_left(0);
}

static void test_list_failures(void **state)
{
    (void)state;
    gsys_SetLogSink(test_gsys_KeepReport);
    add_list(2);
    assert_failures_end_the_program("list", load_list);
    gsys_SetLogSink(NULL);
}

/* The file fits into the memory, the list of its materials does not. */
static void load_new_list(void)
{
    halHelper_LoadMaterialList_46C416("list", NULL, NULL, 0, 0, 1, 0);
}

static void test_list_without_memory_for_the_materials(void **state)
{
    void *rest;

    (void)state;
    add_list(2);
    start_with_file("list", TEST_FULL_SIZE);
    rest = gsys_Malloc_5846F0((unsigned int)(gsys_GetCurrentFreeMemory_584B00() - g_file_size - 5), 0);
    assert_non_null(rest);
    assert_true(test_gsys_EndsTheProgram(load_new_list));
    gsys_free_584960(rest);
}

static void test_list_too_short(void **state)
{
    static const int sizes[] = {4, 12, 16, 20, 55};

    (void)state;
    add_list(1);

    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i)
    {
        start_with_file("list", sizes[i]);
        assert_true(test_gsys_EndsTheProgram(load_list));
    }
}

static void test_list_cut_in_the_last_texture(void **state)
{
    (void)state;
    add_list(3);
    start_with_file("list", g_file_size - 1);
    assert_true(test_gsys_EndsTheProgram(load_list));
    start_with_file("list", g_file_size - 40);
    assert_true(test_gsys_EndsTheProgram(load_list));
}

static void test_list_with_a_wrong_size(void **state)
{
    static const uint32_t sizes[] = {0, 51, 1000, 0x7FFFFFFF, 0x80000000u, 0xFFFFFFFFu, 0xFFFFFFF9u, 0xFFFFFFFCu};
    int second;

    (void)state;
    add_list(1);
    add_padding();
    second = add_chunk(8, 4, 0, "file name");

    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i)
    {
        put_dword(second, sizes[i]);
        start_with_file("list", TEST_FULL_SIZE);
        assert_true(test_gsys_EndsTheProgram(load_list));
    }
}

/* What a texture file may not have. The rules one by one are in test_texture_check. */

static void test_texture_that_cannot_be_read(void **state)
{
    static const struct
    {
        int at; /* from the start of the texture info */
        int value;
    } damages[] = {
        {0x00, 0},      /* no pixels */
        {0x00, 51},     /* pixels over the texture info */
        {0x00, 60},     /* pixels one byte too far */
        {0x24, 0},      /* no name */
        {0x24, 100},    /* name past the end */
        {0x28, 0},      /* no width */
        {0x2A, 0},      /* no height */
        {0x28, 16},     /* more pixels than the file has */
        {0x2C, 2},      /* two levels */
        {0x2E, 0x0000}, /* 16 colors without a palette */
        {0x2E, 0x0005}, /* twice as many bits for a pixel */
        {0x2E, 0x0006}, /* unknown pixels */
        {0x2E, 0x0404}, /* no alpha map */
    };

    (void)state;

    for (size_t i = 0; i < sizeof(damages) / sizeof(damages[0]); ++i)
    {
        files_setup(NULL);
        add_chunk(8, 8, 9, "a name");
        put_word(4 + damages[i].at, damages[i].value);
        start_with_file("single", TEST_FULL_SIZE);

        if (!test_gsys_EndsTheProgram(load_single))
        {
            fail_msg("damage %d is not noticed", (int)i);
        }
    }
}

static void test_name_has_at_most_15_characters(void **state)
{
    (void)state;
    add_chunk(8, 8, 9, "fifteen letters");
    start_with_file("single", TEST_FULL_SIZE);
    load_single();
    assert_string_equal(g_records[0].name, "fifteen letters");
    files_setup(NULL);
    add_chunk(8, 8, 9, "sixteen letters.");
    start_with_file("single", TEST_FULL_SIZE);
    assert_true(test_gsys_EndsTheProgram(load_single));
    files_setup(NULL);
    add_chunk(8, 8, 9, "seventeen letters");
    start_with_file("single", TEST_FULL_SIZE);
    assert_true(test_gsys_EndsTheProgram(load_single));
}

/* Every texture of a file is checked, not only the first. */
static void test_list_with_a_bad_last_texture(void **state)
{
    int last;

    (void)state;
    add_list(2);
    add_padding();
    last = add_chunk(8, 4, 0, "file name");
    put_word(last + 4 + 0x2E, 0x0006);
    start_with_file("list", TEST_FULL_SIZE);
    assert_true(test_gsys_EndsTheProgram(load_list));
}

/* halHelper_LoadMaterialList_46C416: textures the caller needs and has room for */

static char g_log[1024];

static void keep_log(const char *text)
{
    size_t length = strlen(g_log);

    snprintf(g_log + length, sizeof(g_log) - length, "%s", text);
}

static void load_list_of_two_to_four(void)
{
    halHelper_LoadMaterialList_46C416("list", "tex", g_list, 0, 0, 2, 4);
}

static void test_list_with_too_few_textures(void **state)
{
    (void)state;
    add_list(1);
    start_with_file("list", TEST_FULL_SIZE);
    assert_true(test_gsys_EndsTheProgram(load_list_of_two_to_four));
}

static void test_list_with_room_for_four(void **state)
{
    (void)state;

    for (int count = 2; count <= 6; ++count)
    {
        int used = count < 4 ? count : 4;

        files_setup(NULL);
        memset(g_list, 0x55, sizeof(g_list));
        g_log[0] = 0;
        add_list(count);
        start_with_file("list", TEST_FULL_SIZE);
        gsys_SetLogSink(keep_log);
        load_list_of_two_to_four();
        gsys_SetLogSink(NULL);
        assert_int_equal(g_record_count, used);
        assert_int_equal(g_list[used - 1], TEST_MATERIAL + used - 1);

        for (int i = used; i < 8; ++i)
        {
            assert_int_equal(g_list[i], 0x5555);
        }

        assert_int_equal(strstr(g_log, "only the first 4 are used") != NULL, count > 4);
        assert_nothing_is_left(0);
    }
}

/* shadows_EnsureMaterialLoaded_487710 */

static void load_shadow(void)
{
    shadows_EnsureMaterialLoaded_487710(3);
}

static void test_shadows(void **state)
{
    (void)state;
    add_list(TEST_SHADOWS);
    start_with_file("pl_crafts/shadows_TM", TEST_FULL_SIZE);
    shadows_ResetMaterialCache_48882E();
    load_shadow();

    /* The class it was asked for, then classes 9 to 12. */
    assert_int_equal(g_record_count, 5);
    assert_int_equal(g_records[0].pixel, 30);
    assert_int_equal(g_records[1].pixel, 90);
    assert_int_equal(g_records[4].pixel, 120);
    assert_int_equal(g_records[0].format, TEST_FORMAT | 0x2000);
    assert_int_equal(shadows_MaterialByClass_704CA0[3], TEST_MATERIAL);
    assert_int_equal(shadows_MaterialByClass_704CA0[12], TEST_MATERIAL + 4);
    assert_int_equal(shadows_MaterialByClass_704CA0[13], 0xFFFF);
    assert_nothing_is_left(0);
}

static void test_shadows_with_13_textures(void **state)
{
    (void)state;
    add_list(TEST_SHADOWS - 1);
    start_with_file("pl_crafts/shadows_TM", TEST_FULL_SIZE);
    shadows_ResetMaterialCache_48882E();
    assert_true(test_gsys_EndsTheProgram(load_shadow));
}

/* halHelper_LoadStripAsMaterials_46C68D */

static int16_t g_strip[8];

static void load_strip(void)
{
    halHelper_LoadStripAsMaterials_46C68D("strip", "aa", 4, g_strip, 8, 0, 3);
}

static void test_strip_of_materials(void **state)
{
    (void)state;
    add_chunk(12, 14, 1, "strip name");
    start_with_file("strip", TEST_FULL_SIZE);
    halHelper_LoadStripAsMaterials_46C68D("strip", "aa", 4, g_strip, 8, 0x4000, 3);
    assert_int_equal(g_record_count, 3);

    for (int i = 0; i < 3; ++i)
    {
        char name[16];

        snprintf(name, sizeof(name), "aa_%d", i);
        assert_int_equal(g_strip[i], TEST_MATERIAL + i);
        assert_string_equal(g_records[i].name, name);
        assert_string_equal(g_records[i].texture_name, name);
        assert_int_equal(g_records[i].height, 4);
        assert_int_equal(g_records[i].width, 12);
        assert_int_equal(g_records[i].pixel, 1 + 4 * i);
        assert_int_equal(g_records[i].format, TEST_FORMAT | 0x4000);
    }

    assert_nothing_is_left(0);
}

static void test_strip_with_more_slices_than_fit(void **state)
{
    (void)state;
    memset(g_strip, 0x55, sizeof(g_strip));
    add_chunk(12, 40, 1, "strip name");
    start_with_file("strip", TEST_FULL_SIZE);
    halHelper_LoadStripAsMaterials_46C68D("strip", "aa", 4, g_strip, 5, 0, 5);
    assert_int_equal(g_record_count, 5);
    assert_int_equal(g_strip[4], TEST_MATERIAL + 4);
    assert_int_equal(g_strip[5], 0x5555);
    assert_nothing_is_left(0);
}

/* The names of the slices are longer than the one in the file, which ends with it. */
static void test_strip_with_a_short_name(void **state)
{
    (void)state;
    add_chunk(8, 8, 1, "abcdefg");
    assert_int_equal(g_file_size % 16, 0);
    put_dword(4 + 0x24, (uint32_t)(g_file_size - 4 - 1));
    start_with_file("strip", TEST_FULL_SIZE);
    halHelper_LoadStripAsMaterials_46C68D("strip", "a long name", 4, g_strip, 8, 0, 1);
    assert_string_equal(g_records[1].texture_name, "a long name_1");
    assert_nothing_is_left(0);
}

static void test_strip_failures(void **state)
{
    (void)state;
    add_chunk(12, 14, 1, "strip name");
    assert_failures_end_the_program("strip", load_strip);
    start_with_file("strip", g_file_size - 1);
    assert_true(test_gsys_EndsTheProgram(load_strip));
    start_with_file("strip", 30);
    assert_true(test_gsys_EndsTheProgram(load_strip));
}

static void test_strip_with_too_few_slices(void **state)
{
    (void)state;
    add_chunk(12, 11, 1, "strip name");
    start_with_file("strip", TEST_FULL_SIZE);
    assert_true(test_gsys_EndsTheProgram(load_strip));
}

/* An 8-bit alpha map with a value for 8 x 8 pixels fits the texture, but not a slice of 4 rows. */
static void test_strip_with_an_alpha_map(void **state)
{
    (void)state;
    add_chunk(8, 16, 1, "strip name");
    put_word(4 + 0x2E, 0x0404);
    put_dword(4 + 0x04, TEST_INFO_SIZE);
    g_file[4 + 0x2D] = 3;
    start_with_file("strip", TEST_FULL_SIZE);
    assert_true(test_gsys_EndsTheProgram(load_strip));
}

/* texAnim_LoadAnimation_48C617 */

static void load_animation(void)
{
    texAnim_LoadAnimation_48C617("animated", "anim");
}

static void test_animation(void **state)
{
    (void)state;

    for (int padded = 1; padded >= 0; --padded)
    {
        for (int count = 1; count <= 4; ++count)
        {
            uint16_t slot;

            files_setup(NULL);
            add_list(count);

            if (padded)
            {
                add_padding();
            }

            start_with_file("anim", TEST_FULL_SIZE);
            texAnim_AllocTable_48C380(2);
            g_free_memory = gsys_GetCurrentFreeMemory_584B00();
            slot = texAnim_LoadAnimation_48C617("animated", "anim");
            assert_int_equal(slot, 0);
            assert_nothing_is_left(20 + count * TEST_FRAME_SIZE);
            texAnim_SetAnimParams_48C451(slot, 1.0f, 0);

            for (int i = 0; i < count; ++i)
            {
                assert_int_equal(texAnim_GetCurrentFrame_48C4F0(slot), i);
                texAnim_Update_48C52A(1.0f);
            }

            assert_int_equal(texAnim_GetCurrentFrame_48C4F0(slot), 0);
            texAnim_FreeTable_48C3EE();
        }
    }
}

static void test_animation_without_a_material(void **state)
{
    (void)state;
    start_with_file(NULL, 0);
    texAnim_AllocTable_48C380(1);
    g_free_memory = gsys_GetCurrentFreeMemory_584B00();
    g_log[0] = 0;
    gsys_SetLogSink(keep_log);
    assert_int_equal(texAnim_LoadAnimation_48C617("another", "anim"), 0xFFFF);
    gsys_SetLogSink(NULL);
    assert_non_null(strstr(g_log, "\"anim\" is not shown, there is no material \"another\""));
    assert_nothing_is_left(0);
    texAnim_FreeTable_48C3EE();
}

static void test_animation_failures(void **state)
{
    (void)state;
    add_list(2);
    add_padding();
    texAnim_AllocTable_48C380(16);
    assert_failures_end_the_program("anim", load_animation);
}

static void test_animation_damaged(void **state)
{
    static const uint32_t sizes[] = {0, 51, 1000, 0x7FFFFFFF, 0xFFFFFFFFu, 0xFFFFFFFCu};
    int second;

    (void)state;
    texAnim_AllocTable_48C380(16);
    add_list(1);
    add_padding();
    second = add_chunk(8, 4, 0, "file name");
    add_padding();
    start_with_file("anim", 12);
    assert_true(test_gsys_EndsTheProgram(load_animation));
    start_with_file("anim", g_file_size - 8);
    assert_true(test_gsys_EndsTheProgram(load_animation));

    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i)
    {
        put_dword(second, sizes[i]);
        start_with_file("anim", TEST_FULL_SIZE);
        assert_true(test_gsys_EndsTheProgram(load_animation));
    }
}

/* The renderer reads a frame with the size and the format of the material. */
static void test_animation_that_does_not_fit_its_material(void **state)
{
    static const struct
    {
        int width;
        int height;
        int format;
        int map_scale;
        int material_format;
        bool fits;
    } cases[] = {
        {8, 4, 0x0004, 0, 0x0304, true}, /* only the edges are treated in another way */
        {16, 4, 0x0004, 0, 0x0004, false}, {8, 8, 0x0004, 0, 0x0004, false},
        {8, 4, 0x0005, 0, 0x0004, false},                                    /* other pixels */
        {8, 4, 0x8004, 0, 0x0004, false},                                    /* alpha */
        {8, 4, 0x0004, 0, 0x8004, false},  {8, 4, 0x4004, 0, 0x0004, false}, /* color key */
        {8, 4, 0x0404, 1, 0x0004, false},                                    /* alpha map */
        {8, 4, 0x0004, 1, 0x0404, false},  {8, 4, 0x0404, 1, 0x0404, true},
        {8, 4, 0x0404, 0, 0x0404, false}, /* a map with one value for each pixel */
    };

    (void)state;

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        bool ended;

        /* The second frame is large enough for all formats. */
        files_setup(NULL);
        add_list(1);
        put_word(4 + 0x2E, cases[i].material_format & 0x0404);
        put_dword(4 + 0x04, TEST_INFO_SIZE);
        g_file[4 + 0x2D] = 1;
        add_padding();
        {
            int at = add_chunk(32, 8, 0, "file name");

            put_word(at + 4 + 0x28, cases[i].width);
            put_word(at + 4 + 0x2A, cases[i].height);
            put_word(at + 4 + 0x2E, cases[i].format);
            put_dword(at + 4 + 0x04, TEST_INFO_SIZE);
            g_file[at + 4 + 0x2D] = (uint8_t)cases[i].map_scale;
        }

        g_material_format = (uint16_t)cases[i].material_format;

        /* The first frame fits all materials but the one with alpha. */
        start_with_file("anim", TEST_FULL_SIZE);
        texAnim_AllocTable_48C380(1);
        ended = test_gsys_EndsTheProgram(load_animation);

        if (ended == cases[i].fits)
        {
            fail_msg("case %d: ended %d", (int)i, ended);
        }
    }
}

static void test_current_frame_without_an_animation(void **state)
{
    (void)state;
    start_with_file(NULL, 0);
    texAnim_AllocTable_48C380(2);
    memset(texAnim_TAnimTab_64C1AC, 0, 2 * 16);
    assert_int_equal(texAnim_GetCurrentFrame_48C4F0(0), 0);
    assert_int_equal(texAnim_GetCurrentFrame_48C4F0(1), 0);
    assert_int_equal(texAnim_GetCurrentFrame_48C4F0(2), 0);
    assert_int_equal(texAnim_GetCurrentFrame_48C4F0(0xFFFF), 0);
    texAnim_FreeTable_48C3EE();
}

/* A source with an animation of frames that share no more than a row of pixels, more than fit into the archive. */
#define TEST_FRAME_CHUNK (TEST_CHUNK_HEADER + 20)

static int g_frames;

static bool find_frames(void *context, const char *package, const char *path, struct gsys_source_file *file)
{
    (void)context;

    if (strcmp(package, "data") != 0 || strcmp(path, "anim") != 0)
    {
        return false;
    }

    file->file = &g_frames;
    file->size = g_frames * TEST_FRAME_CHUNK;
    file->wantsCache = false;
    return true;
}

static bool read_frames(void *context, void *file, int offset, int size, void *buffer)
{
    (void)context;
    (void)file;
    assert_int_equal(offset % TEST_FRAME_CHUNK, 0);
    memset(buffer, 0, (size_t)size);

    for (int at = 0; at < size; at += TEST_FRAME_CHUNK)
    {
        uint8_t *chunk = (uint8_t *)buffer + at;

        *(uint32_t *)chunk = TEST_FRAME_CHUNK - 4;
        *(uint32_t *)(chunk + 4) = TEST_INFO_SIZE;
        *(uint32_t *)(chunk + 4 + 0x24) = TEST_INFO_SIZE + 16;
        *(uint16_t *)(chunk + 4 + 0x28) = 8;
        *(uint16_t *)(chunk + 4 + 0x2A) = 4;
        chunk[4 + 0x2C] = 1;
        *(uint16_t *)(chunk + 4 + 0x2E) = TEST_FORMAT;
    }

    return true;
}

static void release_frames(void *context, void *file)
{
    (void)context;
    (void)file;
}

static void test_animation_with_too_many_frames(void **state)
{
    static const struct gsys_source source = {"frames", NULL, find_frames, read_frames, release_frames};

    (void)state;
    start_with_file(NULL, 0);
    texAnim_AllocTable_48C380(4);
    assert_true(gsys_AddSource(&source, 0));

    /* More frames than 16 bits can count. */
    g_frames = INT16_MAX + 1;
    assert_true(test_gsys_EndsTheProgram(load_animation));

    /* The size of all frames has more than 32 bits: 2^32 for 16384 frames. */
    g_frames = 16384;
    g_frame_size = 262144;
    assert_true(test_gsys_EndsTheProgram(load_animation));
    assert_true(gsys_RemoveSource(&source));
}

/* data_LoadPicture, through its callers */

static void load_picture(void)
{
    backdrop_CreateFromNative_427CBC("logo", 64, 32, 0);
}

static void load_picture_with_alpha(void)
{
    backdrop_CreateFromNative_427CBC("logo", 64, 32, 1);
}

/* A picture that is as long as its header says. */
static void make_picture(int format, int width, int height, int palette_size, int pixel_bits)
{
    files_setup(NULL);
    put_word(0, format);
    put_word(4, width);
    put_word(6, height);
    g_file_size = 12 + palette_size + width * height * pixel_bits / 8;
    assert_true(g_file_size <= (int)sizeof(g_file));
    memset(g_file + 12 + palette_size, 77, (size_t)(g_file_size - 12 - palette_size));
}

static void free_picture(struct backdrop *picture)
{
    gsys_free_584960(picture->layer->layerMap);
    gsys_free_584960(picture->layer);
    gsys_free_584960(picture->materialIds);
    gsys_free_584960(picture);
}

static void test_picture_formats(void **state)
{
    static const struct
    {
        int format;
        int palette_size;
        int pixel_bits;
    } formats[] = {
        {0x0000, 48, 4}, {0x8000, 64, 4}, {0x0001, 768, 8}, {0x8001, 1024, 8}, {0x0002, 0, 16},
        {0x8002, 0, 16}, {0x8003, 0, 32}, {0x8004, 0, 8},   {0x0005, 0, 8},
    };

    (void)state;

    for (size_t i = 0; i < sizeof(formats) / sizeof(formats[0]); ++i)
    {
        struct backdrop *picture;

        make_picture(formats[i].format, 128, 32, formats[i].palette_size, formats[i].pixel_bits);
        start_with_file("backdrop/logo", TEST_FULL_SIZE);
        picture = backdrop_CreateFromNative_427CBC("logo", 64, 32, 0);
        assert_int_equal(g_record_count, 2);
        assert_int_equal(g_records[g_record_count - 1].pixel, 77);
        assert_int_equal(g_records[0].format, formats[i].format);
        free_picture(picture);
        assert_nothing_is_left(0);

        /* One byte is missing. */
        start_with_file("backdrop/logo", g_file_size - 1);
        assert_true(test_gsys_EndsTheProgram(load_picture));
    }
}

static void test_picture_that_cannot_be_read(void **state)
{
    static const struct
    {
        int format;
        int width;
        int height;
    } pictures[] = {
        {0x0005, 0, 32},  {0x0005, 64, 0},  {0x0005, 65, 32},   {0x0005, 96, 32}, {0x0005, 64, 33},
        {0x0005, 32, 32}, {0x0005, 64, 16}, {0x0005, 1088, 32}, {0x0006, 64, 32}, {0x8005, 64, 32},
        {0x0405, 64, 32}, {0x0802, 64, 32}, {0x0003, 64, 32},   {0x0004, 64, 32},
    };

    (void)state;

    for (size_t i = 0; i < sizeof(pictures) / sizeof(pictures[0]); ++i)
    {
        /* The file is long enough for all but the largest. */
        make_picture(pictures[i].format, 64, 32, 0, 32);
        put_word(4, pictures[i].width);
        put_word(6, pictures[i].height);
        start_with_file("backdrop/logo", TEST_FULL_SIZE);

        if (!test_gsys_EndsTheProgram(load_picture))
        {
            fail_msg("picture %d is not refused", (int)i);
        }
    }

    start_with_file("backdrop/logo", 11);
    assert_true(test_gsys_EndsTheProgram(load_picture_with_alpha));
}

/* The fillings of the big texts are always read as 16 bits for a pixel. */

static void load_fillings(void)
{
    fonts_LoadFxMaterials_4339A3(1);
}

static void test_filling_of_a_text(void **state)
{
    (void)state;
    make_picture(0x0005, 20, 15, 0, 16);
    start_with_file("fonts/yellow_bnt", g_file_size - 1);
    assert_true(test_gsys_EndsTheProgram(load_fillings));
    assert_int_equal(g_record_count, 0);

    /* This one is loaded, the next is missing. */
    start_with_file("fonts/yellow_bnt", TEST_FULL_SIZE);
    assert_true(test_gsys_EndsTheProgram(load_fillings));
    assert_int_equal(g_record_count, 1);
    assert_int_equal(g_records[0].width, 20);
    assert_int_equal(g_records[0].format, 0x8002);
}

/* data_LoadRawDataOfSize */

static void load_100_bytes(void)
{
    gsys_free_584960(data_LoadRawDataOfSize("bytes", 100));
}

static void test_file_of_a_fixed_size(void **state)
{
    (void)state;
    start_with_file("bytes", 99);
    assert_true(test_gsys_EndsTheProgram(load_100_bytes));
    start_with_file("bytes", 100);
    load_100_bytes();
    start_with_file("bytes", 101);
    load_100_bytes();
    assert_nothing_is_left(0);
    start_with_file(NULL, 0);
    assert_true(test_gsys_EndsTheProgram(load_100_bytes));
}

/* fonts_LoadDefinition_432E5A */

static void make_font(int size)
{
    g_file_size = size;

    for (int i = 0; i < size; ++i)
    {
        g_file[i] = (uint8_t)(i / 7);
    }
}

static void load_font(void)
{
    fonts_LoadDefinition_432E5A(NULL, TEST_FONT, 1, 8);
}

static void free_font(void)
{
    struct font_definition *font = fonts_Definitions_5EF920[TEST_FONT];

    gsys_free_584960(font->mapping);
    gsys_free_584960(font->materialIdsSolid);
    gsys_free_584960(font->materialIdsAlpha);
    gsys_free_584960(font->layers[0]);
    gsys_free_584960(font->offsetPool);
    gsys_free_584960(font->materialPool);
}

static int font_setup(void **state)
{
    fonts_InitDefinitions_432D40();
    fonts_Definitions_5EF920[TEST_FONT]->mipmapLevels = 1;
    return files_setup(state);
}

static void test_font(void **state)
{
    (void)state;
    make_font(TEST_FONT_SIZE);
    start_with_file("fonts/subtitle8", TEST_FULL_SIZE);
    load_font();
    assert_int_equal(g_record_count, 51);
    assert_int_equal(g_records[50].height, 10);
    assert_int_equal(g_records[50].pixel, g_file[12 + 50 * 36]);
    assert_int_equal(fonts_Definitions_5EF920[TEST_FONT]->materialIdsSolid[50], TEST_MATERIAL + 50);
    assert_nothing_is_left(TEST_FONT_MEMORY);
    free_font();
    assert_nothing_is_left(0);
}

static void test_font_failures(void **state)
{
    (void)state;
    make_font(TEST_FONT_SIZE);
    assert_failures_end_the_program("fonts/subtitle8", load_font);
}

static void test_font_too_short(void **state)
{
    (void)state;
    make_font(TEST_FONT_SIZE);
    start_with_file("fonts/subtitle8", TEST_FONT_SIZE - 1);
    assert_true(test_gsys_EndsTheProgram(load_font));
    start_with_file("fonts/subtitle8", 8);
    assert_true(test_gsys_EndsTheProgram(load_font));
}

/* An archive with both sizes of the font. The font asks for two. */
static void start_with_two_sizes(const char *small_name, int small_size)
{
    static struct test_gsys_package package;
    struct gsys_resource_entry *folder;

    fonts_Definitions_5EF920[TEST_FONT]->mipmapLevels = 2;
    make_font(TEST_FONT_SIZE);
    test_gsys_StopManager();
    test_gsys_InitPackage(&package);
    test_gsys_AddFile(&package, "weapon_info", "abcd", 4);
    folder = test_gsys_OpenDirectory(&package, "fonts");
    test_gsys_AddFile(&package, "subtitle8", g_file, TEST_FONT_SIZE);
    test_gsys_AddFile(&package, small_name, g_file, small_size);
    test_gsys_CloseDirectory(&package, folder);
    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "data", &package);
    assert_true(test_gsys_WriteArchive(&g_archive));
    assert_true(test_gsys_StartManager());
    game_DataResourceId_7051F0 = gsys_RegisterResource_586B90("data");
    g_free_memory = gsys_GetCurrentFreeMemory_584B00();
}

static void test_font_of_two_sizes(void **state)
{
    (void)state;
    start_with_two_sizes("subtitle8_mm1", TEST_FONT_SMALL_SIZE);
    load_font();
    assert_int_equal(g_records[50].levels, 2);
    assert_int_equal(g_records[50].small_pixel, g_file[12 + 50 * 12]);
    assert_nothing_is_left(TEST_FONT_MEMORY);
    free_font();

    files_setup(NULL);
    start_with_two_sizes("another", TEST_FONT_SMALL_SIZE);
    load_font();
    assert_int_equal(g_records[50].levels, 1);
    assert_nothing_is_left(TEST_FONT_MEMORY);
    free_font();
}

static void test_font_with_a_short_second_size(void **state)
{
    (void)state;
    start_with_two_sizes("subtitle8_mm1", TEST_FONT_SMALL_SIZE - 1);
    assert_true(test_gsys_EndsTheProgram(load_font));
}

/* The file is only in the other package, whose files belong to no font. */
static void test_font_in_another_package(void **state)
{
    static struct test_gsys_package package;
    static struct test_gsys_package other_package;
    struct gsys_resource_entry *folder;

    (void)state;
    make_font(TEST_FONT_SIZE);
    test_gsys_StopManager();
    test_gsys_InitPackage(&package);
    test_gsys_AddFile(&package, "weapon_info", "abcd", 4);
    test_gsys_InitPackage(&other_package);
    folder = test_gsys_OpenDirectory(&other_package, "fonts");
    test_gsys_AddFile(&other_package, "subtitle8", g_file, TEST_FONT_SIZE);
    test_gsys_CloseDirectory(&other_package, folder);
    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "data", &package);
    test_gsys_AddPackage(&g_archive, "data2", &other_package);
    assert_true(test_gsys_WriteArchive(&g_archive));
    assert_true(test_gsys_StartManager());
    game_DataResourceId_7051F0 = gsys_RegisterResource_586B90("data");
    gsys_RegisterResource_586B90("data2");
    assert_true(test_gsys_EndsTheProgram(load_font));
}

/* addCraft_ValidateKoelschResource_4D9D92 */

static float g_tint;

/* A table of textures at table_at, with the offsets of pixels and name in every entry. */
static void make_koelsch(int table_at, int count)
{
    g_file_size = table_at + count * 52;
    put_dword(4, (uint32_t)table_at);

    for (int i = 0; i < count; ++i)
    {
        put_dword(table_at + i * 52 + 4, 8);
        put_dword(table_at + i * 52 + 40, 8);
    }

    put_word(table_at, count);
}

static float *validate_koelsch(int size)
{
    float *result;

    start_with_file("koelsch_HMT", size);
    result = addCraft_ValidateKoelschResource_4D9D92(&g_tint);
    assert_nothing_is_left(0);
    return result;
}

static void test_koelsch(void **state)
{
    (void)state;
    make_koelsch(8, 3);
    assert_ptr_equal(validate_koelsch(TEST_FULL_SIZE), &g_tint);
    assert_null(addCraft_ValidateKoelschResource_4D9D92(NULL));

    /* The last entry needs only the fields that are read. */
    assert_ptr_equal(validate_koelsch(g_file_size - 8), &g_tint);

    put_dword(8 + 52 + 4, 9);
    assert_null(validate_koelsch(TEST_FULL_SIZE));
    make_koelsch(8, 41);
    assert_null(validate_koelsch(TEST_FULL_SIZE));
}

static void test_koelsch_cut(void **state)
{
    (void)state;
    make_koelsch(8, 3);

    for (int size = 1; size < g_file_size - 8; ++size)
    {
        assert_null(validate_koelsch(size));
    }

    put_dword(4, (uint32_t)g_file_size);
    assert_null(validate_koelsch(TEST_FULL_SIZE));
    put_dword(4, 0xFFFFFFFCu);
    assert_null(validate_koelsch(TEST_FULL_SIZE));
}

static float *volatile g_koelsch_result;

static void load_koelsch(void)
{
    g_koelsch_result = addCraft_ValidateKoelschResource_4D9D92(&g_tint);
}

static void assert_koelsch_is_not_valid(void)
{
    g_koelsch_result = &g_tint;
    assert_false(test_gsys_EndsTheProgram(load_koelsch));
    assert_null(g_koelsch_result);
    test_gsys_UnlockData();
    assert_nothing_is_left(0);
}

static void test_koelsch_missing(void **state)
{
    void *rest;

    (void)state;
    make_koelsch(8, 3);
    start_with_file(NULL, 0);
    assert_koelsch_is_not_valid();
    start_with_file("koelsch_HMT", 0);
    assert_koelsch_is_not_valid();
    start_with_file("koelsch_HMT", TEST_FULL_SIZE);
    assert_true(test_gsys_LockData(0, TEST_MAX_ARCHIVE));
    assert_koelsch_is_not_valid();
    rest = gsys_Malloc_5846F0((unsigned int)(gsys_GetCurrentFreeMemory_584B00() - g_file_size + 1), 0);
    assert_false(test_gsys_EndsTheProgram(load_koelsch));
    assert_null(g_koelsch_result);
    gsys_free_584960(rest);
}

/* weapons_InitModule_4C632F */

/* An archive with a palette of the given size, and the other files of the module. No palette when size is -1. */
static void start_with_palette(int size)
{
    static struct test_gsys_package package;
    struct gsys_resource_entry *folder;

    files_setup(NULL);
    test_gsys_StopManager();
    test_gsys_InitPackage(&package);
    test_gsys_AddFile(&package, "weapon_info", "abcd", 4);
    add_chunk(8, 8, 9, "tie_bomb");
    folder = test_gsys_OpenDirectory(&package, "weapon_spr");
    test_gsys_AddFile(&package, "tie_bomb", g_file, g_file_size);
    test_gsys_CloseDirectory(&package, folder);

    for (int i = 0; i < 2 * TEST_PALETTE_SIZE; ++i)
    {
        g_file[i] = (uint8_t)(i * 3 + i / 256);
    }

    if (size >= 0)
    {
        test_gsys_AddFile(&package, "lights_PAL", g_file, size);
    }

    test_gsys_InitArchive(&g_archive);
    test_gsys_AddPackage(&g_archive, "data", &package);
    assert_true(test_gsys_WriteArchive(&g_archive));
    assert_true(test_gsys_StartManager());
    game_DataResourceId_7051F0 = gsys_RegisterResource_586B90("data");
    g_free_memory = gsys_GetCurrentFreeMemory_584B00();
}

static void test_light_palette(void **state)
{
    (void)state;

    for (int size = TEST_PALETTE_SIZE; size <= 2 * TEST_PALETTE_SIZE; size += 100)
    {
        start_with_palette(size);
        weapons_InitModule_4C632F();
        assert_memory_equal(weapons_LightsPalette_704070, g_file, TEST_PALETTE_SIZE);
        weapons_ShutdownModule_4C64C8();
        assert_nothing_is_left(0);
    }
}

static void test_light_palette_missing(void **state)
{
    (void)state;
    start_with_palette(-1);
    assert_true(test_gsys_EndsTheProgram(weapons_InitModule_4C632F));
}

static void test_light_palette_too_short(void **state)
{
    (void)state;
    start_with_palette(TEST_PALETTE_SIZE - 1);
    assert_true(test_gsys_EndsTheProgram(weapons_InitModule_4C632F));
    start_with_palette(0);
    assert_true(test_gsys_EndsTheProgram(weapons_InitModule_4C632F));
}

/* The engine reports only the first failure of a program: that of test_list_failures, which runs first. */
static void test_report_names_file_and_reason(void **state)
{
    (void)state;
    assert_non_null(strstr(test_gsys_Report(), "\"list\": not found"));
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup(test_list_failures, files_setup),
        cmocka_unit_test(test_report_names_file_and_reason),
        cmocka_unit_test_setup(test_list_of_materials, files_setup),
        cmocka_unit_test_setup(test_list_in_groups_and_names, files_setup),
        cmocka_unit_test_setup(test_list_without_memory_for_the_materials, files_setup),
        cmocka_unit_test_setup(test_list_too_short, files_setup),
        cmocka_unit_test_setup(test_list_cut_in_the_last_texture, files_setup),
        cmocka_unit_test_setup(test_list_with_a_wrong_size, files_setup),
        cmocka_unit_test_setup(test_list_with_a_bad_last_texture, files_setup),
        cmocka_unit_test_setup(test_list_with_too_few_textures, files_setup),
        cmocka_unit_test_setup(test_list_with_room_for_four, files_setup),
        cmocka_unit_test_setup(test_texture_that_cannot_be_read, files_setup),
        cmocka_unit_test_setup(test_name_has_at_most_15_characters, files_setup),
        cmocka_unit_test_setup(test_shadows, files_setup),
        cmocka_unit_test_setup(test_shadows_with_13_textures, files_setup),
        cmocka_unit_test_setup(test_glow_material_is_loaded, files_setup),
        cmocka_unit_test_setup(test_glow_material_failures, files_setup),
        cmocka_unit_test_setup(test_single_material, files_setup),
        cmocka_unit_test_setup(test_single_material_cut, files_setup),
        cmocka_unit_test_setup(test_strip_of_materials, files_setup),
        cmocka_unit_test_setup(test_strip_with_more_slices_than_fit, files_setup),
        cmocka_unit_test_setup(test_strip_with_a_short_name, files_setup),
        cmocka_unit_test_setup(test_strip_failures, files_setup),
        cmocka_unit_test_setup(test_strip_with_too_few_slices, files_setup),
        cmocka_unit_test_setup(test_strip_with_an_alpha_map, files_setup),
        cmocka_unit_test_setup(test_animation, files_setup),
        cmocka_unit_test_setup(test_animation_without_a_material, files_setup),
        cmocka_unit_test_setup(test_animation_failures, files_setup),
        cmocka_unit_test_setup(test_animation_damaged, files_setup),
        cmocka_unit_test_setup(test_animation_that_does_not_fit_its_material, files_setup),
        cmocka_unit_test_setup(test_current_frame_without_an_animation, files_setup),
        cmocka_unit_test_setup(test_animation_with_too_many_frames, files_setup),
        cmocka_unit_test_setup(test_picture_formats, files_setup),
        cmocka_unit_test_setup(test_picture_that_cannot_be_read, files_setup),
        cmocka_unit_test_setup(test_filling_of_a_text, files_setup),
        cmocka_unit_test_setup(test_file_of_a_fixed_size, files_setup),
        cmocka_unit_test_setup(test_font, font_setup),
        cmocka_unit_test_setup(test_font_failures, font_setup),
        cmocka_unit_test_setup(test_font_too_short, font_setup),
        cmocka_unit_test_setup(test_font_of_two_sizes, font_setup),
        cmocka_unit_test_setup(test_font_with_a_short_second_size, font_setup),
        cmocka_unit_test_setup(test_font_in_another_package, font_setup),
        cmocka_unit_test_setup(test_koelsch, files_setup),
        cmocka_unit_test_setup(test_koelsch_cut, files_setup),
        cmocka_unit_test_setup(test_koelsch_missing, files_setup),
        cmocka_unit_test(test_light_palette),
        cmocka_unit_test(test_light_palette_missing),
        cmocka_unit_test(test_light_palette_too_short),
    };

    return cmocka_run_group_tests_name("texture_files", tests, group_setup, group_teardown);
}
