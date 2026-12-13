/**
 * @file test_filio.c
 * @brief Unit tests of the FILIO bundle and ZFilio layers on synthetic files.
 *
 * The layers reach the files through the FILIO service of the layer below them. The tests give them a lower
 * layer that keeps the files in memory, a memory service on malloc and a service table that hands out both, so
 * no file system is used. Bundles and gzip files are built in the tests from the layout in
 * docs/formats/bundle.md and docs/formats/znm.md.
 */

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <cmocka.h>

#include "insane/bundle.h"
#include "insane/filio.h"
#include "insane/memory.h"
#include "insane/zfilio.h"
#include "lecshare/config.h"
#include "lecshare/types.h"

/* ------------------------------------------------------------------ */
/*  In-memory lower FILIO layer                                        */
/* ------------------------------------------------------------------ */

#define MEM_MAX_FILES 8
#define MEM_MAX_NAME 300

struct mem_file
{
    char name[MEM_MAX_NAME];
    unsigned char *data;
    int size;
};

struct mem_handle
{
    struct mem_file *file;
    int position;
};

static struct mem_file g_files[MEM_MAX_FILES];
static int g_open_handles;

static void mem_reset(void)
{
    int i;

    for (i = 0; i < MEM_MAX_FILES; ++i)
    {
        free(g_files[i].data);
    }
    memset(g_files, 0, sizeof(g_files));
}

static struct mem_file *mem_find(const char *name)
{
    int i;

    for (i = 0; i < MEM_MAX_FILES; ++i)
    {
        if (g_files[i].name[0] && _stricmp(g_files[i].name, name) == 0)
        {
            return &g_files[i];
        }
    }
    return NULL;
}

/* Adds (or replaces) a file holding a copy of @p size bytes. */
static void mem_add(const char *name, const void *data, int size)
{
    struct mem_file *file = mem_find(name);
    int i;

    for (i = 0; !file && i < MEM_MAX_FILES; ++i)
    {
        if (!g_files[i].name[0])
        {
            file = &g_files[i];
        }
    }
    assert_non_null(file);
    free(file->data);
    strcpy_s(file->name, sizeof(file->name), name);
    file->data = (unsigned char *)malloc(size > 0 ? (size_t)size : 1);
    assert_non_null(file->data);
    if (size > 0)
    {
        memcpy(file->data, data, (size_t)size);
    }
    file->size = size;
}

static void *__cdecl mem_Open(const char *path, const char *mode)
{
    struct mem_file *file = mem_find(path);
    struct mem_handle *handle;

    if (!file && (mode[0] == 'w' || mode[0] == 'a'))
    {
        mem_add(path, "", 0);
        file = mem_find(path);
    }
    if (!file)
    {
        return NULL;
    }
    handle = (struct mem_handle *)calloc(1, sizeof(*handle));
    assert_non_null(handle);
    handle->file = file;
    ++g_open_handles;
    return handle;
}

static int __cdecl mem_Close(void *handle)
{
    free(handle);
    --g_open_handles;
    return 0;
}

static int __cdecl mem_Read(void *handle, void *buffer, int size)
{
    struct mem_handle *h = (struct mem_handle *)handle;
    int left = h->file->size - h->position;

    if (size > left)
    {
        size = left;
    }
    if (size <= 0)
    {
        return 0;
    }
    memcpy(buffer, h->file->data + h->position, (size_t)size);
    h->position += size;
    return size;
}

static int __cdecl mem_Write(void *handle, void *data, unsigned int size)
{
    struct mem_handle *h = (struct mem_handle *)handle;
    unsigned char *grown = (unsigned char *)realloc(h->file->data, (size_t)h->position + size + 1);

    assert_non_null(grown);
    h->file->data = grown;
    memcpy(grown + h->position, data, size);
    h->position += (int)size;
    if (h->position > h->file->size)
    {
        h->file->size = h->position;
    }
    return (int)size;
}

static int __cdecl mem_Tell(void *handle)
{
    return ((struct mem_handle *)handle)->position;
}

static int __cdecl mem_Seek(void *handle, int offset, int origin)
{
    struct mem_handle *h = (struct mem_handle *)handle;
    int base = origin == 0 ? 0 : origin == 1 ? h->position : h->file->size;

    h->position = base + offset;
    if (h->position < 0)
    {
        h->position = 0;
    }
    return 0;
}

static int __cdecl mem_GetSize(void *handle)
{
    return ((struct mem_handle *)handle)->file->size;
}

static struct insane_filio_vtable g_mem_filio = {
    mem_Open, mem_Close, mem_Read, mem_Write, mem_Tell, mem_Seek, mem_GetSize,
};

/* ------------------------------------------------------------------ */
/*  Memory service and service table                                   */
/* ------------------------------------------------------------------ */

static int g_allocations;

static void *__cdecl test_Alloc(int size, const char *file, int line)
{
    (void)file;
    (void)line;
    ++g_allocations;
    return malloc((size_t)size);
}

static void __cdecl test_Free(void *ptr, const char *file, int line)
{
    (void)file;
    (void)line;
    if (ptr)
    {
        --g_allocations;
    }
    free(ptr);
}

static void *__cdecl test_Realloc(void *ptr, int size, const char *file, int line)
{
    (void)file;
    (void)line;
    return realloc(ptr, (size_t)size);
}

static struct memory_buffers_vtable g_memory = {test_Alloc, test_Free, test_Realloc};

/* The FILIO service each share hands out: the in-memory layer, or the bundle layer for ZFilio over bundles. */
static struct insane_filio_vtable *g_bundle_lower = &g_mem_filio;
static struct insane_filio_vtable *g_zfilio_lower = &g_mem_filio;
static int g_printf_calls;

static int __cdecl share_Register(char *name, void *func)
{
    (void)name;
    (void)func;
    return 0;
}

static int __cdecl share_Unregister(const char *name)
{
    (void)name;
    return 0;
}

static void *share_Lookup(const char *name, struct insane_filio_vtable *filio)
{
    if (strcmp(name, "FILIO.chainto") == 0)
    {
        return filio;
    }
    if (strcmp(name, "MEMORY.buffers") == 0)
    {
        return &g_memory;
    }
    return NULL;
}

static void *__cdecl share_GetForBundle(const char *name, const void *config)
{
    (void)config;
    return share_Lookup(name, g_bundle_lower);
}

static void *__cdecl share_GetForZfilio(const char *name, const void *config)
{
    (void)config;
    return share_Lookup(name, g_zfilio_lower);
}

static int __cdecl share_Release(void *func)
{
    (void)func;
    return 0;
}

static int share_Printf(const char *format, ...)
{
    (void)format;
    ++g_printf_calls;
    return 0;
}

static struct lec_share g_bundle_share = {
    share_Register, share_Unregister, share_GetForBundle, share_Release, NULL, NULL, NULL, NULL, share_Printf,
};

static struct lec_share g_zfilio_share = {
    share_Register, share_Unregister, share_GetForZfilio, share_Release, NULL, NULL, NULL, NULL, share_Printf,
};

/* ------------------------------------------------------------------ */
/*  Synthetic bundles                                                  */
/* ------------------------------------------------------------------ */

#define TEST_KEY 0xAA
#define TEST_SLOTS 16
#define ENTRY_SIZE 252
#define RAW_HEADER_SIZE 0x22

struct test_file
{
    const char *name; /* Full path as stored: upper case. */
    const char *data;
};

struct test_bundle
{
    unsigned char *bytes;
    int size;
    int bnhd_length;
};

static void put_be32(unsigned char *p, uint32_t value)
{
    p[0] = (unsigned char)(value >> 24);
    p[1] = (unsigned char)(value >> 16);
    p[2] = (unsigned char)(value >> 8);
    p[3] = (unsigned char)value;
}

static void put_le32(unsigned char *p, uint32_t value)
{
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
    p[2] = (unsigned char)(value >> 16);
    p[3] = (unsigned char)(value >> 24);
}

/* Rolling name hash (hash mode not 0) as described in docs/formats/bundle.md. */
static uint32_t name_hash(const char *name)
{
    uint32_t hash = (uint32_t)strlen(name);
    uint32_t rolling = 0xABCD;

    for (; *name; ++name)
    {
        unsigned char c = (unsigned char)*name;
        if (c >= 'a' && c <= 'z')
        {
            c = (unsigned char)(c - 32);
        }
        rolling = rolling * 37 + c;
        hash ^= rolling;
    }
    return hash;
}

/* Offset of entry @p index inside the bundle file. */
static int entry_offset(int index)
{
    return 16 + RAW_HEADER_SIZE + 2 * TEST_SLOTS + ENTRY_SIZE * index;
}

/* Builds a bundle of @p count files (sorted by slot, as the original files are). @p with_data adds the BNDT
 * chunk; without it the bundle is directory-only. */
static struct test_bundle build_bundle(const struct test_file *files, int count, int with_data)
{
    struct test_bundle bundle;
    int order[8];
    int slot[8];
    int data_offset = 0;
    int total_data = 0;
    int i;
    int j;
    unsigned char *p;

    assert_true(count <= 8);
    for (i = 0; i < count; ++i)
    {
        order[i] = i;
        slot[i] = (int)(name_hash(files[i].name) & (TEST_SLOTS - 1));
        total_data += (int)strlen(files[i].data);
    }
    for (i = 1; i < count; ++i)
    { /* insertion sort by slot */
        for (j = i; j > 0 && slot[order[j - 1]] > slot[order[j]]; --j)
        {
            int t = order[j];
            order[j] = order[j - 1];
            order[j - 1] = t;
        }
    }

    bundle.bnhd_length = RAW_HEADER_SIZE + 2 * TEST_SLOTS + ENTRY_SIZE * count;
    bundle.size = 16 + bundle.bnhd_length + (with_data ? 8 + total_data : 0);
    bundle.bytes = (unsigned char *)calloc(1, (size_t)bundle.size);
    assert_non_null(bundle.bytes);
    p = bundle.bytes;

    memcpy(p, "BUND", 4);
    put_be32(p + 4, (uint32_t)(bundle.size - 8));
    memcpy(p + 8, "BNHD", 4);
    put_be32(p + 12, (uint32_t)bundle.bnhd_length);
    p[16] = 0x0C; /* hash mode: rolling hash */
    put_le32(p + 16 + 0x06, TEST_SLOTS);
    put_le32(p + 16 + 0x0A, (uint32_t)count);
    p[16 + 0x0E] = TEST_KEY;

    for (i = 0; i < TEST_SLOTS; ++i)
    { /* empty slots hold the entry count */
        int first = count;
        for (j = count - 1; j >= 0; --j)
        {
            if (slot[order[j]] == i)
            {
                first = j;
            }
        }
        p[16 + RAW_HEADER_SIZE + 2 * i] = (unsigned char)first;
        p[16 + RAW_HEADER_SIZE + 2 * i + 1] = (unsigned char)(first >> 8);
    }

    for (i = 0; i < count; ++i)
    {
        const struct test_file *file = &files[order[i]];
        unsigned char *entry = p + entry_offset(i);
        int length = (int)strlen(file->data);
        size_t k;

        for (k = 0; k <= strlen(file->name); ++k)
        {
            entry[k] = (unsigned char)(file->name[k] ^ TEST_KEY);
        }
        put_le32(entry + 200, (uint32_t)length);
        put_le32(entry + 204, (uint32_t)data_offset);
        if (with_data)
        {
            memcpy(p + 16 + bundle.bnhd_length + 8 + data_offset, file->data, (size_t)length);
        }
        data_offset += length;
    }
    if (with_data)
    {
        memcpy(p + 16 + bundle.bnhd_length, "BNDT", 4);
        put_be32(p + 16 + bundle.bnhd_length + 4, (uint32_t)total_data);
    }
    return bundle;
}

static const struct test_file g_files_abc[] = {
    {"\\DIR\\A.TXT", "alpha"},
    {"\\DIR\\B.TXT", "bravo-bravo"},
    {"\\DIR\\SUB\\C.TXT", "charlie"},
};

/* ------------------------------------------------------------------ */
/*  Layer setup                                                        */
/* ------------------------------------------------------------------ */

static int g_bundle_started;
static int g_zfilio_started;

static void start_bundle(void)
{
    assert_int_equal(bundle_InitBundleModule_51E6D8(&g_bundle_share, NULL), 0);
    assert_int_equal(bundle_SetConfig_51E765(LEC_CFG_DATA_PATH, "", 0), 0);
    assert_int_equal(bundle_Startup_51E8EB(), 0);
    g_bundle_started = 1;
}

static void start_zfilio(void)
{
    assert_int_equal(zfilio_InitZFilioModule_51E020(&g_zfilio_share, NULL), 0);
    assert_int_equal(zfilio_Startup_51E11C(), 0);
    g_zfilio_started = 1;
}

static int setup(void **state)
{
    (void)state;
    mem_reset();
    g_open_handles = 0;
    g_allocations = 0;
    g_printf_calls = 0;
    g_bundle_lower = &g_mem_filio;
    g_zfilio_lower = &g_mem_filio;
    return 0;
}

static int teardown(void **state)
{
    (void)state;
    if (g_zfilio_started)
    {
        zfilio_Cleanup_51E1B5();
        zfilio_Shutdown_51E0F6();
        g_zfilio_started = 0;
    }
    if (g_bundle_started)
    {
        /* Cleanup frees the directories but leaves an archive file open (as the original). */
        bundle_Cleanup_51EBD3();
        bundle_Shutdown_51E8B4();
        g_bundle_started = 0;
    }
    mem_reset();
    return 0;
}

static void add_bundle(const char *name, struct test_bundle bundle)
{
    mem_add(name, bundle.bytes, bundle.size);
    free(bundle.bytes);
}

/* Opens @p path in the bundle layer and reads it whole into @p out; returns the length read or -1. */
static int read_bundled(const char *path, char *out, int size)
{
    struct bundle_file_handle *handle = bundle_Open_51ED88((char *)path, "rb");
    int length;

    if (!handle)
    {
        return -1;
    }
    length = bundle_Read_51F725(handle, out, size);
    bundle_CloseHandle_51F6D7(handle);
    return length;
}

/* ------------------------------------------------------------------ */
/*  Bundle layer: valid files                                          */
/* ------------------------------------------------------------------ */

static void test_bundle_open_finds_every_file(void **state)
{
    char buffer[32];
    int i;

    (void)state;
    add_bundle("BUNDLE.000", build_bundle(g_files_abc, 3, 1));
    start_bundle();

    for (i = 0; i < 3; ++i)
    {
        int length = read_bundled(g_files_abc[i].name, buffer, sizeof(buffer));
        assert_int_equal(length, (int)strlen(g_files_abc[i].data));
        assert_memory_equal(buffer, g_files_abc[i].data, (size_t)length);
    }
    assert_int_equal(g_printf_calls, 0);
}

static void test_bundle_open_ignores_case(void **state)
{
    char buffer[32];

    (void)state;
    add_bundle("BUNDLE.000", build_bundle(g_files_abc, 3, 1));
    start_bundle();

    assert_int_equal(read_bundled("\\dir\\sub\\c.txt", buffer, sizeof(buffer)), 7);
    assert_memory_equal(buffer, "charlie", 7);
}

static void test_bundle_open_prefixes_relative_path_with_data_path(void **state)
{
    char buffer[32];

    (void)state;
    add_bundle("BUNDLE.000", build_bundle(g_files_abc, 3, 1));
    start_bundle();
    assert_int_equal(bundle_SetConfig_51E765(LEC_CFG_DATA_PATH, "\\dir\\", 0), 0);

    assert_int_equal(read_bundled("b.txt", buffer, sizeof(buffer)), 11);
    assert_memory_equal(buffer, "bravo-bravo", 11);
}

static void test_bundle_seek_and_tell_stay_inside_the_file(void **state)
{
    struct bundle_file_handle *handle;
    char buffer[32];

    (void)state;
    add_bundle("BUNDLE.000", build_bundle(g_files_abc, 3, 1));
    start_bundle();

    handle = bundle_Open_51ED88("\\DIR\\B.TXT", "rb");
    assert_non_null(handle);
    bundle_Seek_51F8CF(handle, 6, 0);
    assert_int_equal(bundle_Tell_51F89F(handle), 6);
    assert_int_equal(bundle_Read_51F725(handle, buffer, sizeof(buffer)), 5);
    assert_memory_equal(buffer, "bravo", 5);
    bundle_Seek_51F8CF(handle, -3, 2);
    assert_int_equal(bundle_Read_51F725(handle, buffer, 2), 2);
    assert_memory_equal(buffer, "av", 2);
    bundle_Seek_51F8CF(handle, 100, 0);
    assert_int_equal(bundle_Tell_51F89F(handle), 11);
    bundle_Seek_51F8CF(handle, -100, 1);
    assert_int_equal(bundle_Tell_51F89F(handle), 0);
    bundle_CloseHandle_51F6D7(handle);
}

static void test_bundle_open_passes_missing_file_to_next_layer(void **state)
{
    char buffer[32];

    (void)state;
    add_bundle("BUNDLE.000", build_bundle(g_files_abc, 3, 1));
    mem_add("\\DIR\\LOOSE.TXT", "loose", 5);
    start_bundle();

    assert_int_equal(read_bundled("\\DIR\\LOOSE.TXT", buffer, sizeof(buffer)), 5);
    assert_memory_equal(buffer, "loose", 5);
    assert_null(bundle_Open_51ED88("\\DIR\\NONE.TXT", "rb"));
}

static void test_bundle_open_for_writing_skips_bundles(void **state)
{
    struct bundle_file_handle *handle;

    (void)state;
    add_bundle("BUNDLE.000", build_bundle(g_files_abc, 3, 1));
    start_bundle();

    handle = bundle_Open_51ED88("\\DIR\\A.TXT", "wb");
    assert_non_null(handle);
    assert_non_null(handle->chainHandle); /* a new file in the next layer */
    bundle_CloseHandle_51F6D7(handle);
}

static void test_bundle_directory_only_reads_data_from_prefix(void **state)
{
    char buffer[32];

    (void)state;
    add_bundle("BUNDLE.000", build_bundle(g_files_abc, 3, 0));
    add_bundle("SOURCE\\BUNDLE.000", build_bundle(g_files_abc, 3, 1));
    start_bundle();
    assert_int_equal(bundle_SetConfig_51E765(LEC_CFG_ADD_CONFIG_STRING, "SOURCE\\", 0), 0);

    assert_int_equal(read_bundled("\\DIR\\A.TXT", buffer, sizeof(buffer)), 5);
    assert_memory_equal(buffer, "alpha", 5);
}

static void test_bundle_startup_skips_a_file_that_is_not_a_bundle(void **state)
{
    char buffer[32];

    (void)state;
    mem_add("BUNDLE.000", "ifpr-not-a-bundle", 17);
    add_bundle("BUNDLE.001", build_bundle(g_files_abc, 3, 1));
    start_bundle();

    assert_int_equal(g_printf_calls, 1);
    assert_int_equal(read_bundled("\\DIR\\A.TXT", buffer, sizeof(buffer)), 5);
}

/* ------------------------------------------------------------------ */
/*  Bundle layer: damaged files                                        */
/* ------------------------------------------------------------------ */

/* Starts the layer on a damaged BUNDLE.000 and checks it is skipped as invalid (nothing found, no crash). */
static void expect_invalid_bundle(const unsigned char *bytes, int size)
{
    mem_add("BUNDLE.000", bytes, size);
    start_bundle();
    assert_int_equal(g_printf_calls, 1);
    assert_null(bundle_Open_51ED88("\\DIR\\A.TXT", "rb"));
    assert_int_equal(g_allocations, 0); /* no directory was kept */
}

static void test_bundle_truncated_prologue_is_invalid(void **state)
{
    struct test_bundle bundle = build_bundle(g_files_abc, 3, 1);

    (void)state;
    expect_invalid_bundle(bundle.bytes, 10);
    free(bundle.bytes);
}

static void test_bundle_bad_magic_is_invalid(void **state)
{
    struct test_bundle bundle = build_bundle(g_files_abc, 3, 1);

    (void)state;
    memcpy(bundle.bytes, "BUNX", 4);
    expect_invalid_bundle(bundle.bytes, bundle.size);
    free(bundle.bytes);
}

static void test_bundle_huge_directory_length_is_invalid(void **state)
{
    struct test_bundle bundle = build_bundle(g_files_abc, 3, 1);

    (void)state;
    put_be32(bundle.bytes + 12, 0x7FFFFFFF);
    expect_invalid_bundle(bundle.bytes, bundle.size);
    free(bundle.bytes);
}

static void test_bundle_truncated_directory_is_invalid(void **state)
{
    struct test_bundle bundle = build_bundle(g_files_abc, 3, 1);

    (void)state;
    expect_invalid_bundle(bundle.bytes, 16 + bundle.bnhd_length - 1);
    free(bundle.bytes);
}

static void test_bundle_bad_slot_count_is_invalid(void **state)
{
    static const uint32_t slot_counts[] = {0, 3, 0x20000, 0x80000000u};
    int i;

    (void)state;
    for (i = 0; i < 4; ++i)
    {
        struct test_bundle bundle = build_bundle(g_files_abc, 3, 1);
        put_le32(bundle.bytes + 16 + 0x06, slot_counts[i]);
        expect_invalid_bundle(bundle.bytes, bundle.size);
        free(bundle.bytes);
        teardown(NULL);
        setup(NULL);
    }
}

static void test_bundle_entry_count_past_directory_is_invalid(void **state)
{
    static const uint32_t entry_counts[] = {4, 0xFFFF, 0x7FFFFFFF, 0xFFFFFFFFu};
    int i;

    (void)state;
    for (i = 0; i < 4; ++i)
    {
        struct test_bundle bundle = build_bundle(g_files_abc, 3, 1);
        put_le32(bundle.bytes + 16 + 0x0A, entry_counts[i]);
        expect_invalid_bundle(bundle.bytes, bundle.size);
        free(bundle.bytes);
        teardown(NULL);
        setup(NULL);
    }
}

static void test_bundle_name_without_terminator_matches_nothing(void **state)
{
    static const struct test_file one[] = {{"\\A", "x"}};
    struct test_bundle bundle = build_bundle(one, 1, 1);
    char path[260];
    int i;

    (void)state;
    /* Fill the whole 200-byte name field with an encoded 'A' run and no terminator, and point every hash slot
     * at it, so the lookup compares the names. */
    for (i = 0; i < 200; ++i)
    {
        bundle.bytes[entry_offset(0) + i] = (unsigned char)('A' ^ TEST_KEY);
    }
    memset(bundle.bytes + 16 + RAW_HEADER_SIZE, 0, 2 * TEST_SLOTS);
    add_bundle("BUNDLE.000", bundle);
    start_bundle();

    memset(path, 'A', 201);
    path[201] = 0;
    assert_null(bundle_Open_51ED88(path, "rb"));
}

static void test_bundle_entry_outside_the_data_reads_nothing(void **state)
{
    static const struct
    {
        int offset;
        int length;
    } cases[] = {
        {1000, 5},          /* past the end of the file */
        {-8, 5},            /* negative offset */
        {0, -5},            /* negative length */
        {0x7FFFFFF0, 0x40}, /* offset + length overflows */
    };

    char buffer[32];
    int i;

    (void)state;
    for (i = 0; i < 4; ++i)
    {
        struct test_bundle bundle = build_bundle(g_files_abc, 3, 1);
        int entry;
        for (entry = 0; entry < 3; ++entry)
        {
            put_le32(bundle.bytes + entry_offset(entry) + 200, (uint32_t)cases[i].length);
            put_le32(bundle.bytes + entry_offset(entry) + 204, (uint32_t)cases[i].offset);
        }
        add_bundle("BUNDLE.000", bundle);
        start_bundle();
        assert_int_equal(read_bundled("\\DIR\\A.TXT", buffer, sizeof(buffer)), 0);
        teardown(NULL);
        setup(NULL);
    }
}

static void test_bundle_overlong_path_goes_to_next_layer(void **state)
{
    char path[400];

    (void)state;
    add_bundle("BUNDLE.000", build_bundle(g_files_abc, 3, 1));
    start_bundle();
    assert_int_equal(bundle_SetConfig_51E765(LEC_CFG_DATA_PATH, "\\data\\", 0), 0);

    memset(path, 'x', sizeof(path) - 1);
    path[sizeof(path) - 1] = 0;
    assert_null(bundle_Open_51ED88(path, "rb"));
    memset(path, 'x', 200);
    path[200] = 0;
    assert_null(bundle_Open_51ED88(path, "rb")); /* fits alone, not with the data path */
}

/* ------------------------------------------------------------------ */
/*  Synthetic gzip files                                               */
/* ------------------------------------------------------------------ */

static uint32_t crc32_of(const unsigned char *data, int size)
{
    uint32_t crc = 0xFFFFFFFFu;
    int i;
    int bit;

    for (i = 0; i < size; ++i)
    {
        crc ^= data[i];
        for (bit = 0; bit < 8; ++bit)
        {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

/* Builds a gzip file of @p data with stored deflate blocks of at most 3000 bytes. */
static int build_gzip(const unsigned char *data, int size, unsigned char *out, int capacity)
{
    static const unsigned char header[10] = {0x1F, 0x8B, 8, 0, 0, 0, 0, 0, 0, 11};
    int pos = 0;
    int done = 0;

    assert_true(capacity >= 10 + size + 5 * (size / 3000 + 1) + 8);
    memcpy(out, header, sizeof(header));
    pos = sizeof(header);
    do
    {
        int block = size - done > 3000 ? 3000 : size - done;
        int last = done + block == size;
        out[pos++] = (unsigned char)last; /* BFINAL, BTYPE 00 (stored) */
        out[pos++] = (unsigned char)block;
        out[pos++] = (unsigned char)(block >> 8);
        out[pos++] = (unsigned char)~block;
        out[pos++] = (unsigned char)(~block >> 8);
        memcpy(out + pos, data + done, (size_t)block);
        pos += block;
        done += block;
    } while (done < size);
    put_le32(out + pos, crc32_of(data, size));
    put_le32(out + pos + 4, (uint32_t)size);
    return pos + 8;
}

#define TEXT_SIZE 10000

static unsigned char g_text[TEXT_SIZE];
static unsigned char g_gzip[TEXT_SIZE + 64];

static int make_text_gzip(void)
{
    int i;

    for (i = 0; i < TEXT_SIZE; ++i)
    {
        g_text[i] = (unsigned char)('a' + (i * 7) % 26);
    }
    return build_gzip(g_text, TEXT_SIZE, g_gzip, sizeof(g_gzip));
}

/* ------------------------------------------------------------------ */
/*  ZFilio layer                                                       */
/* ------------------------------------------------------------------ */

static unsigned char g_read[TEXT_SIZE + 16];

static void test_zfilio_reads_and_seeks_a_znm_file(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    mem_add("DATA.ZNM", g_gzip, make_text_gzip());
    start_zfilio();

    handle = zfilio_Open_51E1FA("data.znm", "rb");
    assert_non_null(handle);
    assert_int_equal(handle->isCompressed, 1);
    assert_int_equal(handle->uncompressedSize, TEXT_SIZE);
    assert_int_equal(zfilio_Read_51E460(handle, g_read, TEXT_SIZE), TEXT_SIZE);
    assert_memory_equal(g_read, g_text, TEXT_SIZE);

    zfilio_Seek_51E5E1(handle, 100, 0); /* backward: the stream restarts */
    assert_int_equal(zfilio_Read_51E460(handle, g_read, 50), 50);
    assert_memory_equal(g_read, g_text + 100, 50);
    zfilio_Seek_51E5E1(handle, -10, 2); /* from the end, through the trailer's size */
    assert_int_equal(zfilio_Tell_51E596(handle), TEXT_SIZE - 10);
    assert_int_equal(zfilio_Read_51E460(handle, g_read, 10), 10);
    assert_memory_equal(g_read, g_text + TEXT_SIZE - 10, 10);
    zfilio_Close_51E3F9(handle);
}

static void test_zfilio_reads_a_znm_file_inside_a_bundle(void **state)
{
    struct zfilio_handle *handle;
    int gzip_size = make_text_gzip();

    (void)state;
    /* The bundle builder takes text: build the bundle with an empty file, then append the gzip bytes as its
     * data. */
    {
        static const struct test_file placeholder[] = {{"\\DIR\\T.ZNM", ""}};
        struct test_bundle bundle = build_bundle(placeholder, 1, 1);
        unsigned char *grown = (unsigned char *)realloc(bundle.bytes, (size_t)bundle.size + gzip_size);
        assert_non_null(grown);
        bundle.bytes = grown;
        memcpy(grown + bundle.size, g_gzip, (size_t)gzip_size);
        bundle.size += gzip_size;
        put_be32(grown + 4, (uint32_t)(bundle.size - 8));
        put_be32(grown + 16 + bundle.bnhd_length + 4, (uint32_t)gzip_size);
        put_le32(grown + entry_offset(0) + 200, (uint32_t)gzip_size);
        add_bundle("BUNDLE.000", bundle);
    }
    start_bundle();
    g_zfilio_lower = &bundle_FilioVtable_634850;
    start_zfilio();

    handle = zfilio_Open_51E1FA("\\DIR\\T.ZNM", "rb");
    assert_non_null(handle);
    assert_int_equal(handle->uncompressedSize, TEXT_SIZE);
    assert_int_equal(zfilio_Read_51E460(handle, g_read, TEXT_SIZE), TEXT_SIZE);
    assert_memory_equal(g_read, g_text, TEXT_SIZE);
    zfilio_Close_51E3F9(handle);
}

static void test_zfilio_reads_plain_data_with_znm_extension(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    mem_add("PLAIN.ZNM", "plain text", 10);
    start_zfilio();

    handle = zfilio_Open_51E1FA("PLAIN.ZNM", "rb");
    assert_non_null(handle);
    assert_int_equal(zfilio_Read_51E460(handle, g_read, 10), 10);
    assert_memory_equal(g_read, "plain text", 10);
    zfilio_Close_51E3F9(handle);
}

static void test_zfilio_bad_crc_is_a_read_error(void **state)
{
    struct zfilio_handle *handle;
    int size = make_text_gzip();

    (void)state;
    g_gzip[size - 8] ^= 0xFF;
    mem_add("BAD.ZNM", g_gzip, size);
    start_zfilio();

    handle = zfilio_Open_51E1FA("BAD.ZNM", "rb");
    assert_non_null(handle);
    zfilio_Read_51E460(handle, g_read, TEXT_SIZE + 16);
    assert_int_equal(zfilio_Read_51E460(handle, g_read, 1), -1);
    zfilio_Close_51E3F9(handle);
}

static void test_zfilio_truncated_file_reads_less(void **state)
{
    struct zfilio_handle *handle;
    int size = make_text_gzip();

    (void)state;
    mem_add("CUT.ZNM", g_gzip, size / 2);
    start_zfilio();

    handle = zfilio_Open_51E1FA("CUT.ZNM", "rb");
    assert_non_null(handle);
    assert_true(zfilio_Read_51E460(handle, g_read, TEXT_SIZE) < TEXT_SIZE);
    zfilio_Close_51E3F9(handle);
}

static void test_zfilio_file_shorter_than_footer_has_size_zero(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    mem_add("TINY.ZNM", "\x1f\x8b", 2);
    start_zfilio();

    handle = zfilio_Open_51E1FA("TINY.ZNM", "rb");
    if (handle)
    {
        assert_int_equal(handle->uncompressedSize, 0);
        assert_true(zfilio_Read_51E460(handle, g_read, 10) <= 0);
        zfilio_Close_51E3F9(handle);
    }
}

static void test_zfilio_open_for_writing_passes_through(void **state)
{
    struct zfilio_handle *handle;

    (void)state;
    start_zfilio();

    handle = zfilio_Open_51E1FA("NEW.ZNM", "wb");
    assert_non_null(handle);
    assert_int_equal(handle->isCompressed, 0);
    assert_int_equal(zfilio_Write_51E515(handle, "raw", 3), 3);
    zfilio_Close_51E3F9(handle);
    assert_int_equal(mem_find("NEW.ZNM")->size, 3);
    assert_memory_equal(mem_find("NEW.ZNM")->data, "raw", 3);
}

int main(void)
{
    const struct CMUnitTest filio_tests[] = {
        cmocka_unit_test_setup_teardown(test_bundle_open_finds_every_file, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_open_ignores_case, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_open_prefixes_relative_path_with_data_path, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_seek_and_tell_stay_inside_the_file, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_open_passes_missing_file_to_next_layer, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_open_for_writing_skips_bundles, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_directory_only_reads_data_from_prefix, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_startup_skips_a_file_that_is_not_a_bundle, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_truncated_prologue_is_invalid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_bad_magic_is_invalid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_huge_directory_length_is_invalid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_truncated_directory_is_invalid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_bad_slot_count_is_invalid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_entry_count_past_directory_is_invalid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_name_without_terminator_matches_nothing, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_entry_outside_the_data_reads_nothing, setup, teardown),
        cmocka_unit_test_setup_teardown(test_bundle_overlong_path_goes_to_next_layer, setup, teardown),
        cmocka_unit_test_setup_teardown(test_zfilio_reads_and_seeks_a_znm_file, setup, teardown),
        cmocka_unit_test_setup_teardown(test_zfilio_reads_a_znm_file_inside_a_bundle, setup, teardown),
        cmocka_unit_test_setup_teardown(test_zfilio_reads_plain_data_with_znm_extension, setup, teardown),
        cmocka_unit_test_setup_teardown(test_zfilio_bad_crc_is_a_read_error, setup, teardown),
        cmocka_unit_test_setup_teardown(test_zfilio_truncated_file_reads_less, setup, teardown),
        cmocka_unit_test_setup_teardown(test_zfilio_file_shorter_than_footer_has_size_zero, setup, teardown),
        cmocka_unit_test_setup_teardown(test_zfilio_open_for_writing_passes_through, setup, teardown),
    };

    /* ZFilio compares extensions against its table, which holds .gz by default: the game adds .znm. */
    zfilio_Configure_51E061(1, ".znm", 0);
    return cmocka_run_group_tests(filio_tests, NULL, NULL);
}
