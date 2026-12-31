/**
 * @file test_readjpeg.c
 * @brief Tests of the JPEG reader of the menu pictures, its glue over the library, and scoundrel_media_DecodeImage.
 *
 * The test makes its own pictures: 16 x 16 pixels in four blocks. The block at the top left has one color, the others
 * another one, so a wrong row or column shows. A file that is refused has to give back its memory and its file.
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

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "ijg/ijg.h"
#include "insane/bitmap.h"
#include "insane/memory.h"
#include "insane/stdfile.h"
#include "lecshare/types.h"
#include "readjpeg/readjpeg.h"

#include "scoundrel_api.h"

#define TEST_SIDE 16
#define TEST_BLOCK_SIDE 8
#define TEST_MAX_FILE 4096
#define TEST_MAX_PATH 200

/* The other three blocks have this value in every component. */
#define TEST_REST 128

/* Results of readjpeg without a name in the code. */
#define TEST_NO_HANDLE_MEMORY (-1)
#define TEST_NO_WORK_BITMAP (-101)
#define TEST_NOT_OPENED (-103)

/* Markers */
#define TEST_BASELINE 0xC0
#define TEST_PROGRESSIVE 0xC2
#define TEST_NO_ADOBE (-1)

/* Memory the heap may use for itself while a test repeats a call this many times. A picture takes more than 20 KB. */
#define TEST_REPEATS 20
#define TEST_HEAP_NOISE 16384

/* The picture */

struct test_picture
{
    int marker;          /* TEST_BASELINE or TEST_PROGRESSIVE */
    int width;           /* written to the header; the data are always 16 x 16 pixels */
    int height;          /* as width */
    int components;      /* 1, 3 or 4 */
    int adobe_transform; /* color transform of the Adobe segment, or TEST_NO_ADOBE */
    int ac_scans;        /* progressive: how often each component gets its scan of the higher coefficients */
    bool ac_first;       /* progressive: one such scan comes before that of the brightness, which is an error */
    int restart;         /* number of the first restart marker + 1 (1 is right), 0 = none; one after each block */
    int first[4];        /* value of each component in the block at the top left, 128 +- 32..63 or 128 */
};

struct test_file
{
    uint8_t data[TEST_MAX_FILE];
    int size;
    uint32_t bits;
    int bit_count;
};

static const struct test_picture g_color = {
    .marker = TEST_BASELINE,
    .width = TEST_SIDE,
    .height = TEST_SIDE,
    .components = 3,
    .adobe_transform = TEST_NO_ADOBE,
    .first = {160, 128, 160},
};

static const struct test_picture g_grey = {
    .marker = TEST_BASELINE,
    .width = TEST_SIDE,
    .height = TEST_SIDE,
    .components = 1,
    .adobe_transform = TEST_NO_ADOBE,
    .first = {160},
};

static void put(struct test_file *file, const void *bytes, int size)
{
    assert_true(file->size + size <= TEST_MAX_FILE);
    memcpy(file->data + file->size, bytes, (size_t)size);
    file->size += size;
}

static void put_byte(struct test_file *file, int value)
{
    uint8_t byte = (uint8_t)value;

    put(file, &byte, 1);
}

static void put_bits(struct test_file *file, int value, int count)
{
    file->bits = (file->bits << count) | (uint32_t)value;
    file->bit_count += count;

    while (file->bit_count >= 8)
    {
        int byte = (file->bits >> (file->bit_count - 8)) & 0xFF;

        put_byte(file, byte);

        if (byte == 0xFF)
        {
            put_byte(file, 0);
        }

        file->bit_count -= 8;
    }
}

/* Fills the last byte of a scan with ones. */
static void end_bits(struct test_file *file)
{
    while (file->bit_count % 8 != 0)
    {
        put_bits(file, 1, 1);
    }

    file->bits = 0;
}

static void put_scan_header(struct test_file *file, const struct test_picture *picture, int component, int first,
                            int last)
{
    int count = component < 0 ? picture->components : 1;

    put_byte(file, 0xFF);
    put_byte(file, 0xDA);
    put_byte(file, 0);
    put_byte(file, 6 + 2 * count);
    put_byte(file, count);

    for (int i = 0; i < count; ++i)
    {
        put_byte(file, (component < 0 ? i : component) + 1);
        put_byte(file, 0);
    }

    put_byte(file, first);
    put_byte(file, last);
    put_byte(file, 0);
}

/* The brightness of a block is coded as the change from the block before: 00 = none, 01 and 6 bits = 32 to 63. */
static void put_change(struct test_file *file, int change)
{
    if (change == 0)
    {
        put_bits(file, 0, 2);
        return;
    }

    assert_in_range(abs(change), 32, 63);
    put_bits(file, 1, 2);
    put_bits(file, change > 0 ? change : change + 63, 6);
}

/* Scan of the higher coefficients: four blocks without any. */
static void put_ac_scan(struct test_file *file, const struct test_picture *picture, int component)
{
    put_scan_header(file, picture, component, 1, 63);
    put_bits(file, 0, 4);
    end_bits(file);
}

static void make_file(struct test_file *file, const struct test_picture *picture)
{
    static const uint8_t jfif[] = {0xFF, 0xE0, 0, 16, 'J', 'F', 'I', 'F', 0, 1, 1, 0, 0, 1, 0, 1, 0, 0};
    static const uint8_t adobe[] = {0xFF, 0xEE, 0, 14, 'A', 'd', 'o', 'b', 'e', 0, 100, 0, 0, 0, 0};
    static const uint8_t dqt[] = {0xFF, 0xDB, 0, 67, 0};
    static const uint8_t dht_dc[] = {0xFF, 0xC4, 0, 21, 0x00, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6};
    /* One code of 1 bit: 0 = end of the block. */
    static const uint8_t dht_ac[] = {0xFF, 0xC4, 0, 20, 0x10, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    bool progressive = picture->marker == TEST_PROGRESSIVE;

    memset(file, 0, sizeof(*file));
    put_byte(file, 0xFF);
    put_byte(file, 0xD8);

    if (picture->adobe_transform == TEST_NO_ADOBE)
    {
        put(file, jfif, sizeof(jfif));
    }
    else
    {
        put(file, adobe, sizeof(adobe));
        put_byte(file, picture->adobe_transform);
    }

    put(file, dqt, sizeof(dqt));

    for (int i = 0; i < 64; ++i)
    {
        put_byte(file, 8);
    }

    put_byte(file, 0xFF);
    put_byte(file, picture->marker);
    put_byte(file, 0);
    put_byte(file, 8 + 3 * picture->components);
    put_byte(file, 8);
    put_byte(file, picture->height >> 8);
    put_byte(file, picture->height & 0xFF);
    put_byte(file, picture->width >> 8);
    put_byte(file, picture->width & 0xFF);
    put_byte(file, picture->components);

    for (int i = 0; i < picture->components; ++i)
    {
        put_byte(file, i + 1);
        put_byte(file, 0x11);
        put_byte(file, 0);
    }

    put(file, dht_dc, sizeof(dht_dc));
    put(file, dht_ac, sizeof(dht_ac));

    if (picture->restart)
    {
        static const uint8_t dri[] = {0xFF, 0xDD, 0, 4, 0, 1};

        put(file, dri, sizeof(dri));
    }

    if (picture->ac_first)
    {
        put_ac_scan(file, picture, 0);
    }

    put_scan_header(file, picture, -1, 0, progressive ? 0 : 63);

    for (int block = 0; block < 4; ++block)
    {
        for (int i = 0; i < picture->components; ++i)
        {
            int change = picture->first[i] - TEST_REST;

            put_change(file, block == 0 ? change : block == 1 && !picture->restart ? -change : 0);

            if (!progressive)
            {
                put_bits(file, 0, 1);
            }
        }

        if (picture->restart && block < 3)
        {
            end_bits(file);
            put_byte(file, 0xFF);
            put_byte(file, 0xD0 + (picture->restart - 1 + block) % 8);
        }
    }

    end_bits(file);

    for (int scan = 0; scan < picture->ac_scans * picture->components; ++scan)
    {
        put_ac_scan(file, picture, scan % picture->components);
    }

    put_byte(file, 0xFF);
    put_byte(file, 0xD9);
}

/* Services of the reader: files in memory, counted memory, the last line of the log */

struct test_open_file
{
    const struct test_file *file;
    int at;
};

static const struct test_file *g_files[2]; /* "0.jpg" and "1.jpg" */
static int g_open_files;
static int g_blocks;
static int g_refused_block; /* the request that fails, counted from 1; 0 = none */
static int g_requests;
static bool g_read_fails;
static char g_log[1024];

static void *__cdecl test_Alloc(int size, const char *file, int line)
{
    (void)file;
    (void)line;

    if (++g_requests == g_refused_block)
    {
        return NULL;
    }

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

static void *__cdecl test_Realloc(void *block, int size, const char *file, int line)
{
    (void)file;
    (void)line;

    return realloc(block, (size_t)size);
}

static void *__cdecl test_Open(const char *path, const char *mode)
{
    struct test_open_file *open;
    const char *name = path + strlen(path) - 5;
    int index = name[0] - '0';

    (void)mode;

    if (strcmp(name + 1, ".jpg") != 0 || index < 0 || index > 1 || !g_files[index])
    {
        return NULL;
    }

    open = malloc(sizeof(*open));
    assert_non_null(open);
    open->file = g_files[index];
    open->at = 0;
    ++g_open_files;

    return open;
}

static int __cdecl test_Close(void *handle)
{
    --g_open_files;
    free(handle);

    return 0;
}

static int __cdecl test_Read(void *handle, void *buffer, int size)
{
    struct test_open_file *open = handle;
    int left = open->file->size - open->at;

    if (g_read_fails)
    {
        return -1;
    }

    if (size > left)
    {
        size = left;
    }

    memcpy(buffer, open->file->data + open->at, (size_t)size);
    open->at += size;

    return size;
}

static int test_Printf(const char *format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    vsnprintf(g_log, sizeof(g_log), format, arguments);
    va_end(arguments);

    return 0;
}

static struct memory_buffers_vtable g_memory = {test_Alloc, test_Free, test_Realloc};
static struct stdfile_file_vtable g_file_service = {
    .Open_51D360 = test_Open, .Close_51D378 = test_Close, .Read_51D38D = test_Read};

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

/* scoundrel_api.dll */

static HMODULE g_dll;
static int(__cdecl *g_decode)(const char *path, uint8_t **pixels, int *width, int *height);
static void(__cdecl *g_free)(void *pixels);
static char g_folder[MAX_PATH];

/* The test programs are in the folder "tests" next to the DLL. */
static bool load_dll(void)
{
    char path[1024];
    DWORD length = GetModuleFileNameA(NULL, path, sizeof(path));
    char *name;

    if (length == 0 || length >= sizeof(path))
    {
        return false;
    }

    name = strrchr(path, '\\') + 1;

    if (strcpy_s(name, sizeof(path) - (size_t)(name - path), "..\\scoundrel_api.dll") != 0)
    {
        return false;
    }

    g_dll = LoadLibraryA(path);

    if (!g_dll)
    {
        print_error("scoundrel_api.dll does not load: error %lu\n", GetLastError());
        return false;
    }

    *(FARPROC *)&g_decode = GetProcAddress(g_dll, "scoundrel_media_DecodeImage");
    *(FARPROC *)&g_free = GetProcAddress(g_dll, "scoundrel_media_Free");

    return g_decode && g_free;
}

static int group_setup(void **state)
{
    char temp[MAX_PATH - 40];

    (void)state;

    if (!load_dll() || !GetTempPathA(sizeof(temp), temp))
    {
        return -1;
    }

    sprintf_s(g_folder, sizeof(g_folder), "%stest_readjpeg_%lu", temp, GetCurrentProcessId());

    if (!CreateDirectoryA(g_folder, NULL) || bitmap_InitBitmapModule_50D1D0(&g_share, NULL) || bitmap_Startup_50D237())
    {
        return -1;
    }

    return readjpeg_Init_536D90(&g_share, NULL) || readjpeg_Startup_536DF7() ? -1 : 0;
}

static int group_teardown(void **state)
{
    (void)state;

    if (g_dll)
    {
        FreeLibrary(g_dll);
    }

    return RemoveDirectoryA(g_folder) ? 0 : -1;
}

/* Calls */

static int test_setup(void **state)
{
    (void)state;
    memset((void *)g_files, 0, sizeof(g_files));
    g_open_files = 0;
    g_blocks = 0;
    g_refused_block = 0;
    g_requests = 0;
    g_read_fails = false;
    g_log[0] = 0;

    return 0;
}

/* Bytes in use on the heap of the process, which the C runtimes of the test and of the DLL share. */
static size_t heap_in_use(void)
{
    PROCESS_HEAP_ENTRY entry = {0};
    size_t bytes = 0;

    HeapLock(GetProcessHeap());

    while (HeapWalk(GetProcessHeap(), &entry))
    {
        if (entry.wFlags & PROCESS_HEAP_ENTRY_BUSY)
        {
            bytes += entry.cbData;
        }
    }

    HeapUnlock(GetProcessHeap());

    return bytes;
}

static struct insane_bitmap *create_bitmap(void)
{
    struct insane_bitmap *bitmap = NULL;

    assert_int_equal(bitmap_Create_50D2C7(&bitmap, TEST_SIDE, TEST_SIDE, BITMAP_FMT_BGR888), 0);
    assert_non_null(bitmap);
    memset(bitmap->pixels, 0, (size_t)bitmap->stride * TEST_SIDE);

    return bitmap;
}

/* Decodes "0.jpg" and checks that nothing is kept. */
static int decode(const struct test_file *file, struct insane_bitmap *bitmap)
{
    int blocks = g_blocks;
    int result;

    g_files[0] = file;
    result = readjpeg_OpenAndGetFrame_537455(bitmap, NULL, "0.jpg");
    assert_int_equal(g_open_files, 0);
    assert_int_equal(g_blocks, blocks);

    return result;
}

static void assert_pixels(const uint8_t *pixels, int stride, int pixel_size, const int first[3], const int rest[3])
{
    for (int y = 0; y < TEST_SIDE; ++y)
    {
        for (int x = 0; x < TEST_SIDE; ++x)
        {
            const int *expected = x < TEST_BLOCK_SIDE && y < TEST_BLOCK_SIDE ? first : rest;

            for (int i = 0; i < 3; ++i)
            {
                assert_int_equal(pixels[y * stride + x * pixel_size + i], expected[i]);
            }
        }
    }
}

static void assert_decodes_to(const struct test_picture *picture, int red, int green, int blue)
{
    static const int rest[3] = {TEST_REST, TEST_REST, TEST_REST};
    const int first[3] = {red, green, blue};
    struct insane_bitmap *bitmap = create_bitmap();
    struct test_file file;

    make_file(&file, picture);
    assert_int_equal(decode(&file, bitmap), 0);
    assert_pixels(bitmap->pixels, bitmap->stride, 3, first, rest);
    bitmap_Free_50DAE8(&bitmap);
}

/* The file is refused every time, the log names it with the reason, and no memory stays with the library. */
static void assert_refused(const struct test_file *file, const char *reason)
{
    struct insane_bitmap *bitmap = create_bitmap();
    size_t before;

    assert_int_equal(decode(file, bitmap), READJPEG_ERROR_PICTURE);
    assert_non_null(strstr(g_log, "\"0.jpg\""));
    assert_non_null(strstr(g_log, reason));
    before = heap_in_use();

    for (int i = 0; i < TEST_REPEATS; ++i)
    {
        assert_int_equal(decode(file, bitmap), READJPEG_ERROR_PICTURE);
    }

    assert_true(heap_in_use() < before + TEST_HEAP_NOISE);

    for (int i = 0; i < bitmap->stride * TEST_SIDE; ++i)
    {
        assert_int_equal(((uint8_t *)bitmap->pixels)[i], 0);
    }

    bitmap_Free_50DAE8(&bitmap);
}

static void assert_picture_refused(const struct test_picture *picture, const char *reason)
{
    struct test_file file;

    make_file(&file, picture);
    assert_refused(&file, reason);
}

/* Pictures the reader takes */

static void test_readjpeg_color_is_decoded(void **state)
{
    (void)state;
    assert_decodes_to(&g_color, 205, 137, 160);
}

static void test_readjpeg_grey_is_decoded(void **state)
{
    (void)state;
    assert_decodes_to(&g_grey, 160, 160, 160);
}

static void test_readjpeg_rgb_is_decoded(void **state)
{
    struct test_picture picture = g_color;

    (void)state;
    picture.adobe_transform = 0;
    picture.first[1] = 90;
    assert_decodes_to(&picture, 160, 90, 160);
}

static void test_readjpeg_progressive_is_decoded(void **state)
{
    struct test_picture picture = g_color;

    (void)state;
    picture.marker = TEST_PROGRESSIVE;
    picture.ac_scans = 1;
    assert_decodes_to(&picture, 205, 137, 160);
}

static void test_readjpeg_restart_markers_are_decoded(void **state)
{
    struct test_picture picture = g_color;

    (void)state;
    picture.restart = 1;
    assert_decodes_to(&picture, 205, 137, 160);
}

/* Files it refuses */

static void test_readjpeg_missing_file_is_not_opened(void **state)
{
    struct readjpeg_handle *handle = NULL;

    (void)state;
    assert_int_equal(decode(NULL, NULL), TEST_NOT_OPENED);
    assert_int_equal(readjpeg_Open_536FED(&handle, "0.jpg"), TEST_NOT_OPENED);
    assert_null(handle);
}

/* 199 characters fit, 200 do not. */
static void test_readjpeg_long_path_is_not_opened(void **state)
{
    struct readjpeg_handle *handle = NULL;
    char path[TEST_MAX_PATH + 1];
    struct test_file file;

    (void)state;
    make_file(&file, &g_color);
    g_files[0] = &file;
    memset(path, 'a', sizeof(path));
    strcpy_s(path + TEST_MAX_PATH - 5, 6, "0.jpg");
    assert_int_equal(readjpeg_Open_536FED(&handle, path), TEST_NOT_OPENED);
    assert_int_equal(g_requests, 0);
    assert_int_equal(readjpeg_Open_536FED(&handle, path + 1), 0);
    readjpeg_Close_53713F(&handle);
    assert_int_equal(g_blocks, 0);
}

static void test_readjpeg_empty_file_is_refused(void **state)
{
    struct test_file file = {0};

    (void)state;
    assert_refused(&file, "Empty input file");
}

static void test_readjpeg_other_file_is_refused(void **state)
{
    struct test_file file = {0};

    (void)state;
    put(&file, "BM, a picture of another kind", 29);
    assert_refused(&file, "Not a JPEG file");
}

static void test_readjpeg_cmyk_is_refused(void **state)
{
    struct test_picture picture = g_color;

    (void)state;
    picture.components = 4;
    picture.first[3] = 160;
    assert_picture_refused(&picture, "Only pictures in color");
    picture.adobe_transform = 2;
    assert_picture_refused(&picture, "Only pictures in color");
}

static void test_readjpeg_too_large_is_refused(void **state)
{
    struct test_picture picture = g_color;
    struct readjpeg_handle *handle = NULL;
    struct test_file file;

    (void)state;
    picture.width = READJPEG_MAX_SIDE + 1;
    assert_picture_refused(&picture, "too large");
    picture.width = TEST_SIDE;
    picture.height = READJPEG_MAX_SIDE + 1;
    assert_picture_refused(&picture, "too large");

    /* The largest one opens. */
    picture.width = READJPEG_MAX_SIDE;
    picture.height = READJPEG_MAX_SIDE;
    make_file(&file, &picture);
    g_files[0] = &file;
    assert_int_equal(readjpeg_Open_536FED(&handle, "0.jpg"), 0);
    readjpeg_Close_53713F(&handle);
    assert_int_equal(g_blocks, 0);
}

static void test_readjpeg_too_many_scans_are_refused(void **state)
{
    struct test_picture picture = g_grey;

    (void)state;
    picture.marker = TEST_PROGRESSIVE;
    picture.ac_scans = IJG_MAX_SCANS - 1;
    assert_decodes_to(&picture, 160, 160, 160);
    picture.ac_scans = IJG_MAX_SCANS;
    assert_picture_refused(&picture, "Too many scans");
}

/* The library itself only warns of each of these and goes on. */
static void test_readjpeg_damaged_data_are_refused(void **state)
{
    struct test_picture picture = g_color;
    struct test_file file;

    (void)state;
    make_file(&file, &g_color);
    memset(file.data + file.size - 6, 0xFE, 3);
    assert_refused(&file, "bad Huffman code");

    /* The end marker comes before the last blocks. */
    make_file(&file, &g_color);
    memmove(file.data + file.size - 5, file.data + file.size - 2, 2);
    file.size -= 3;
    assert_refused(&file, "premature end of data segment");

    picture.restart = 2;
    assert_picture_refused(&picture, "found marker 0xd1 instead of RST0");

    picture.restart = 0;
    picture.marker = TEST_PROGRESSIVE;
    picture.ac_first = true;
    assert_picture_refused(&picture, "Inconsistent progression sequence");
}

static void test_readjpeg_read_error_is_refused(void **state)
{
    struct test_file file;

    (void)state;
    make_file(&file, &g_color);
    g_read_fails = true;
    assert_refused(&file, "Empty input file");
}

/* Every length from 1 byte to all but the last one. */
static void assert_cut_refused(const struct test_picture *picture)
{
    struct insane_bitmap *bitmap = create_bitmap();
    struct test_file file;
    int whole;

    make_file(&file, picture);
    whole = file.size;

    for (int size = 1; size < whole; ++size)
    {
        file.size = size;
        assert_int_equal(decode(&file, bitmap), READJPEG_ERROR_PICTURE);
    }

    file.size = whole;
    assert_int_equal(decode(&file, bitmap), 0);
    bitmap_Free_50DAE8(&bitmap);
}

static void test_readjpeg_cut_file_is_refused(void **state)
{
    struct test_picture picture = g_color;
    struct test_file file;

    (void)state;
    assert_cut_refused(&g_color);
    assert_cut_refused(&g_grey);
    picture.marker = TEST_PROGRESSIVE;
    picture.ac_scans = 1;
    assert_cut_refused(&picture);

    make_file(&file, &g_color);
    file.size -= 4;
    assert_refused(&file, "Premature end of JPEG file");
}

static void test_readjpeg_no_memory_is_reported(void **state)
{
    struct test_file file;
    struct insane_bitmap *bitmap = create_bitmap();

    (void)state;
    make_file(&file, &g_color);
    g_requests = 0;
    g_refused_block = 1;
    assert_int_equal(decode(&file, bitmap), TEST_NO_HANDLE_MEMORY);
    g_requests = 0;
    g_refused_block = 2;
    assert_int_equal(decode(&file, bitmap), TEST_NO_WORK_BITMAP);
    g_refused_block = 0;
    assert_int_equal(decode(&file, bitmap), 0);
    bitmap_Free_50DAE8(&bitmap);
}

/* Several readers */

static void test_readjpeg_two_readers_have_own_errors(void **state)
{
    static const int rest[3] = {TEST_REST, TEST_REST, TEST_REST};
    static const int first[3] = {205, 137, 160};
    struct insane_bitmap *bitmap = create_bitmap();
    struct readjpeg_handle *good = NULL;
    struct readjpeg_handle *bad = NULL;
    struct test_file good_file;
    struct test_file bad_file;
    int width = 0;
    int height = 0;

    (void)state;
    make_file(&good_file, &g_color);
    make_file(&bad_file, &g_grey);
    bad_file.size -= 4;
    g_files[0] = &good_file;
    g_files[1] = &bad_file;

    /* The bad picture has a good header: its error comes while the good one is open. */
    assert_int_equal(readjpeg_Open_536FED(&good, "0.jpg"), 0);
    assert_int_equal(readjpeg_Open_536FED(&bad, "1.jpg"), 0);
    assert_int_equal(readjpeg_GetFrame_53721C(bad, bitmap, NULL), READJPEG_ERROR_PICTURE);
    assert_non_null(strstr(g_log, "\"1.jpg\""));
    readjpeg_Close_53713F(&bad);
    assert_null(bad);

    assert_int_equal(readjpeg_GetFrameInfo_5371AB(good, &width, &height, NULL, NULL, NULL), 0);
    assert_int_equal(width, TEST_SIDE);
    assert_int_equal(height, TEST_SIDE);
    assert_int_equal(readjpeg_GetFrame_53721C(good, bitmap, NULL), 0);
    assert_pixels(bitmap->pixels, bitmap->stride, 3, first, rest);
    readjpeg_Close_53713F(&good);
    assert_int_equal(g_open_files, 0);
    bitmap_Free_50DAE8(&bitmap);
    assert_int_equal(g_blocks, 0);
}

static void test_readjpeg_opened_only_gives_memory_back(void **state)
{
    struct readjpeg_handle *handle;
    struct test_file file;
    size_t before = 0;

    (void)state;
    make_file(&file, &g_color);
    g_files[0] = &file;

    for (int i = 0; i <= TEST_REPEATS; ++i)
    {
        assert_int_equal(readjpeg_Open_536FED(&handle, "0.jpg"), 0);
        /* Without a bitmap nothing is decoded. */
        assert_int_equal(readjpeg_GetFrame_53721C(handle, NULL, NULL), 0);
        readjpeg_Close_53713F(&handle);

        if (i == 0)
        {
            before = heap_in_use();
        }
    }

    assert_true(heap_in_use() < before + TEST_HEAP_NOISE);
    assert_int_equal(g_blocks, 0);
    assert_int_equal(g_open_files, 0);
}

/* The glue with a picture in memory */

static int read_memory(const struct test_file *file, ijg_error_mgr *error, uint8_t pixels[TEST_SIDE * TEST_SIDE])
{
    struct jpeg_decompress_struct cinfo;
    int rows = 0;

    cinfo.err = jpeg_InitErrorMgr_53DAF0(error);

    if (ijg_jpeg_CreateDecompress_53D0F0(&cinfo) && ijg_MemorySrc(&cinfo, file->data, (unsigned long)file->size) &&
        ijg_jpeg_read_header_53D28C(&cinfo, TRUE) == JPEG_HEADER_OK && ijg_jpeg_start_decompress_53DE80(&cinfo))
    {
        assert_int_equal(cinfo.output_components, 1);

        while (rows < TEST_SIDE)
        {
            JSAMPROW row = pixels + rows * TEST_SIDE;

            if (!ijg_jpeg_read_scanlines_53E10F(&cinfo, &row, 1))
            {
                break;
            }

            ++rows;
        }

        if (rows == TEST_SIDE && !ijg_jpeg_finish_decompress_53D7E9(&cinfo))
        {
            rows = 0;
        }
    }

    ijg_jpeg_destroy_decompress_53D26A(&cinfo);
    ijg_jpeg_destroy_decompress_53D26A(&cinfo);

    return rows;
}

static void test_readjpeg_memory_source_is_decoded(void **state)
{
    uint8_t pixels[TEST_SIDE * TEST_SIDE];
    ijg_error_mgr error;
    struct test_file file;
    int whole;

    (void)state;
    make_file(&file, &g_grey);
    whole = file.size;
    assert_int_equal(read_memory(&file, &error, pixels), TEST_SIDE);
    assert_string_equal(error.message, "");
    assert_int_equal(pixels[0], 160);
    assert_int_equal(pixels[TEST_BLOCK_SIDE], TEST_REST);
    assert_int_equal(pixels[TEST_BLOCK_SIDE * TEST_SIDE], TEST_REST);

    for (file.size = 0; file.size < whole; ++file.size)
    {
        assert_int_not_equal(read_memory(&file, &error, pixels), TEST_SIDE);
        assert_string_not_equal(error.message, "");
    }
}

static void test_readjpeg_memory_source_stays(void **state)
{
    struct jpeg_decompress_struct cinfo;
    ijg_error_mgr error;
    struct test_file file;

    (void)state;
    make_file(&file, &g_grey);
    cinfo.err = jpeg_InitErrorMgr_53DAF0(&error);
    assert_int_equal(ijg_jpeg_CreateDecompress_53D0F0(&cinfo), 1);
    assert_int_equal(ijg_MemorySrc(&cinfo, file.data, (unsigned long)file.size), 1);
    assert_int_equal(jpeg_StdioSrc_53D90D(&cinfo, &file), 0);
    assert_string_not_equal(error.message, "");
    ijg_jpeg_destroy_decompress_53D26A(&cinfo);
}

/* scoundrel_media_DecodeImage */

static int decode_with_dll(const struct test_file *file, const int first[3])
{
    static const int rest[3] = {TEST_REST, TEST_REST, TEST_REST};
    char path[MAX_PATH];
    uint8_t *pixels = NULL;
    int width = -1;
    int height = -1;
    int result;

    sprintf_s(path, sizeof(path), "%s\\picture.jpg", g_folder);

    if (file)
    {
        FILE *stream;

        assert_int_equal(fopen_s(&stream, path, "wb"), 0);
        assert_int_equal(fwrite(file->data, 1, (size_t)file->size, stream), file->size);
        assert_int_equal(fclose(stream), 0);
    }

    result = g_decode(path, &pixels, &width, &height);

    if (file)
    {
        /* Works only when the DLL has closed the file. */
        assert_true(DeleteFileA(path));
    }

    if (result == SCOUNDREL_MEDIA_OK)
    {
        assert_int_equal(width, TEST_SIDE);
        assert_int_equal(height, TEST_SIDE);

        if (first)
        {
            assert_pixels(pixels, TEST_SIDE * 4, 4, first, rest);
        }

        g_free(pixels);
    }
    else
    {
        assert_null(pixels);
        assert_int_equal(width, 0);
        assert_int_equal(height, 0);
    }

    return result;
}

static void test_readjpeg_dll_pictures_are_decoded(void **state)
{
    static const int color[3] = {160, 137, 205}; /* blue, green, red */
    static const int grey[3] = {160, 160, 160};
    struct test_file file;

    (void)state;
    make_file(&file, &g_color);
    assert_int_equal(decode_with_dll(&file, color), SCOUNDREL_MEDIA_OK);
    make_file(&file, &g_grey);
    assert_int_equal(decode_with_dll(&file, grey), SCOUNDREL_MEDIA_OK);
}

static void test_readjpeg_dll_errors_are_reported(void **state)
{
    static const int color[3] = {160, 137, 205};
    struct test_picture cmyk = g_color;
    struct test_file good;
    struct test_file bad = {0};
    size_t before = 0;

    (void)state;
    make_file(&good, &g_color);
    assert_int_equal(decode_with_dll(NULL, NULL), SCOUNDREL_MEDIA_ERR_OPEN);
    assert_int_equal(decode_with_dll(&bad, NULL), SCOUNDREL_MEDIA_ERR_DECODE);
    put(&bad, "BM, a picture of another kind", 29);
    assert_int_equal(decode_with_dll(&bad, NULL), SCOUNDREL_MEDIA_ERR_DECODE);
    cmyk.components = 4;
    cmyk.first[3] = 160;
    make_file(&bad, &cmyk);
    assert_int_equal(decode_with_dll(&bad, NULL), SCOUNDREL_MEDIA_ERR_DECODE);

    for (bad = good, bad.size = 1; bad.size < good.size; bad.size += 7)
    {
        assert_int_equal(decode_with_dll(&bad, NULL), SCOUNDREL_MEDIA_ERR_DECODE);
    }

    bad.size = good.size - 4;

    for (int i = 0; i <= TEST_REPEATS; ++i)
    {
        assert_int_equal(decode_with_dll(&bad, NULL), SCOUNDREL_MEDIA_ERR_DECODE);

        if (i == 0)
        {
            before = heap_in_use();
        }
    }

    assert_true(heap_in_use() < before + TEST_HEAP_NOISE);
    assert_int_equal(decode_with_dll(&good, color), SCOUNDREL_MEDIA_OK);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup(test_readjpeg_color_is_decoded, test_setup),
        cmocka_unit_test_setup(test_readjpeg_grey_is_decoded, test_setup),
        cmocka_unit_test_setup(test_readjpeg_rgb_is_decoded, test_setup),
        cmocka_unit_test_setup(test_readjpeg_progressive_is_decoded, test_setup),
        cmocka_unit_test_setup(test_readjpeg_restart_markers_are_decoded, test_setup),
        cmocka_unit_test_setup(test_readjpeg_missing_file_is_not_opened, test_setup),
        cmocka_unit_test_setup(test_readjpeg_long_path_is_not_opened, test_setup),
        cmocka_unit_test_setup(test_readjpeg_empty_file_is_refused, test_setup),
        cmocka_unit_test_setup(test_readjpeg_other_file_is_refused, test_setup),
        cmocka_unit_test_setup(test_readjpeg_cmyk_is_refused, test_setup),
        cmocka_unit_test_setup(test_readjpeg_too_large_is_refused, test_setup),
        cmocka_unit_test_setup(test_readjpeg_too_many_scans_are_refused, test_setup),
        cmocka_unit_test_setup(test_readjpeg_damaged_data_are_refused, test_setup),
        cmocka_unit_test_setup(test_readjpeg_read_error_is_refused, test_setup),
        cmocka_unit_test_setup(test_readjpeg_cut_file_is_refused, test_setup),
        cmocka_unit_test_setup(test_readjpeg_no_memory_is_reported, test_setup),
        cmocka_unit_test_setup(test_readjpeg_two_readers_have_own_errors, test_setup),
        cmocka_unit_test_setup(test_readjpeg_opened_only_gives_memory_back, test_setup),
        cmocka_unit_test_setup(test_readjpeg_memory_source_is_decoded, test_setup),
        cmocka_unit_test_setup(test_readjpeg_memory_source_stays, test_setup),
        cmocka_unit_test_setup(test_readjpeg_dll_pictures_are_decoded, test_setup),
        cmocka_unit_test_setup(test_readjpeg_dll_errors_are_reported, test_setup),
    };

    return cmocka_run_group_tests(tests, group_setup, group_teardown);
}
