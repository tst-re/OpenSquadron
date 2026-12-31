/**
 * @file filio_test_layers.c
 * @brief A FILIO layer in memory and the start of the layers above it (see filio_test_layers.h).
 */

#include <limits.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <cmocka.h>

#include "filio_test_layers.h"
#include "insane/bundle.h"
#include "insane/cache.h"
#include "insane/memory.h"
#include "insane/stdfile.h"
#include "insane/streamer.h"
#include "insane/zfilio.h"
#include "lecshare/config.h"
#include "lecshare/types.h"

#define MAX_FILES 8

struct memory_handle
{
    struct test_filio_file *file;
    int position;
    bool appends;
    bool is_read_only;
};

static struct test_filio_file g_files[MAX_FILES];
int test_filio_OpenHandles;
int test_filio_Allocations;
int test_filio_FailingAllocation;
int test_filio_Messages;
int test_filio_Services;
struct virtherc_vtable *test_filio_DebugService;

/* Files in memory */

void test_filio_Reset(void)
{
    int i;

    for (i = 0; i < MAX_FILES; ++i)
    {
        free(g_files[i].data);
    }

    memset(g_files, 0, sizeof(g_files));
    test_filio_OpenHandles = 0;
    test_filio_Allocations = 0;
    test_filio_FailingAllocation = 0;
    test_filio_Messages = 0;
    test_filio_Services = 0;
    test_filio_DebugService = NULL;
}

struct test_filio_file *test_filio_FindFile(const char *name)
{
    int i;

    for (i = 0; i < MAX_FILES; ++i)
    {
        if (g_files[i].name[0] != 0 && _stricmp(g_files[i].name, name) == 0)
        {
            return &g_files[i];
        }
    }

    return NULL;
}

void test_filio_AddFile(const char *name, const void *data, int size)
{
    struct test_filio_file *file = test_filio_FindFile(name);
    int i;

    for (i = 0; i < MAX_FILES && file == NULL; ++i)
    {
        if (g_files[i].name[0] == 0)
        {
            file = &g_files[i];
        }
    }

    assert_non_null(file);
    assert_true(strlen(name) < sizeof(file->name));
    memcpy(file->name, name, strlen(name) + 1);
    free(file->data);
    file->data = (unsigned char *)malloc((size_t)size + 1);
    assert_non_null(file->data);

    if (size > 0)
    {
        memcpy(file->data, data, (size_t)size);
    }

    file->size = size;
}

static void *__cdecl memory_Open(const char *path, const char *mode)
{
    struct test_filio_file *file = test_filio_FindFile(path);
    struct memory_handle *handle;

    if (mode[0] == 'w' || (mode[0] == 'a' && file == NULL))
    {
        test_filio_AddFile(path, "", 0);
        file = test_filio_FindFile(path);
    }

    if (file == NULL)
    {
        return NULL;
    }

    handle = (struct memory_handle *)calloc(1, sizeof(*handle));
    assert_non_null(handle);
    handle->file = file;
    handle->appends = mode[0] == 'a';
    handle->is_read_only = mode[0] == 'r' && strchr(mode, '+') == NULL;
    ++test_filio_OpenHandles;

    return handle;
}

static int __cdecl memory_Close(void *handle)
{
    free(handle);
    --test_filio_OpenHandles;

    return 0;
}

static int __cdecl memory_Read(void *handle, void *buffer, int size)
{
    struct memory_handle *open_file = (struct memory_handle *)handle;
    int left = open_file->file->size - open_file->position;

    if (size > left)
    {
        size = left;
    }

    if (size <= 0)
    {
        return 0;
    }

    memcpy(buffer, open_file->file->data + open_file->position, (size_t)size);
    open_file->position += size;

    return size;
}

static int __cdecl memory_Write(void *handle, void *data, unsigned int size)
{
    struct memory_handle *open_file = (struct memory_handle *)handle;
    struct test_filio_file *file = open_file->file;
    unsigned char *grown;

    if (open_file->is_read_only || size > INT_MAX)
    {
        return 0;
    }

    if (open_file->appends)
    {
        open_file->position = file->size;
    }

    if (open_file->position + (int)size > file->size)
    {
        file->size = open_file->position + (int)size;
        grown = (unsigned char *)realloc(file->data, (size_t)file->size + 1);
        assert_non_null(grown);
        file->data = grown;
    }

    memcpy(file->data + open_file->position, data, size);
    open_file->position += (int)size;

    return (int)size;
}

static int __cdecl memory_Tell(void *handle)
{
    return ((struct memory_handle *)handle)->position;
}

static int __cdecl memory_Seek(void *handle, int offset, int origin)
{
    struct memory_handle *open_file = (struct memory_handle *)handle;
    int base = origin == 0 ? 0 : origin == 1 ? open_file->position : open_file->file->size;

    open_file->position = base + offset;

    if (open_file->position < 0)
    {
        open_file->position = 0;
    }

    if (open_file->position > open_file->file->size)
    {
        open_file->position = open_file->file->size;
    }

    return 0;
}

static int __cdecl memory_Flush(void *handle)
{
    (void)handle;

    return 0;
}

struct insane_filio_vtable test_filio_Memory = {
    memory_Open, memory_Close, memory_Read, memory_Write, memory_Tell, memory_Seek, memory_Flush,
};

/* Memory service and service table */

static void *__cdecl service_Alloc(int size, const char *file, int line)
{
    (void)file;
    (void)line;

    if (test_filio_FailingAllocation > 0 && --test_filio_FailingAllocation == 0)
    {
        return NULL;
    }

    ++test_filio_Allocations;

    return malloc((size_t)size);
}

static void __cdecl service_Free(void *block, const char *file, int line)
{
    (void)file;
    (void)line;
    test_filio_Allocations -= block != NULL;
    free(block);
}

static void *__cdecl service_Realloc(void *block, int size, const char *file, int line)
{
    (void)file;
    (void)line;

    return realloc(block, (size_t)size);
}

static struct memory_buffers_vtable g_memory_service = {service_Alloc, service_Free, service_Realloc};

static int __cdecl share_Register(char *name, void *service)
{
    (void)name;
    (void)service;

    return 0;
}

static int __cdecl share_Unregister(const char *name)
{
    (void)name;

    return 0;
}

/* The next layer of a module is its configuration, which the service table gets with every request. */
static void *__cdecl share_GetService(const char *name, const void *config)
{
    void *service = NULL;

    if (strcmp(name, "FILIO.chainto") == 0 || strcmp(name, "FILIO.io") == 0 || strcmp(name, "FILE.io") == 0)
    {
        service = (void *)(uintptr_t)config;
    }
    else if (strcmp(name, "MEMORY.buffers") == 0 || strcmp(name, "MEMORY.workspace") == 0)
    {
        service = &g_memory_service;
    }
    else if (strcmp(name, "VIRTHERC.debug") == 0)
    {
        service = test_filio_DebugService;
    }

    test_filio_Services += service != NULL;

    return service;
}

static int __cdecl share_Release(void *service)
{
    assert_non_null(service);
    --test_filio_Services;

    return 0;
}

static int share_Printf(const char *format, ...)
{
    (void)format;
    ++test_filio_Messages;

    return 0;
}

struct lec_share test_filio_Share = {
    share_Register, share_Unregister, share_GetService, share_Release, NULL, NULL, NULL, NULL, share_Printf,
};

/* Layers */

static bool g_bundle_runs;
static bool g_zfilio_runs;
static bool g_cache_runs;
static bool g_stdfile_runs;
static bool g_streamer_runs;

void test_filio_StartBundle(struct insane_filio_vtable *lower)
{
    assert_int_equal(bundle_InitBundleModule_51E6D8(&test_filio_Share, lower), 0);
    assert_int_equal(bundle_SetConfig_51E765(LEC_CFG_DATA_PATH, "", LEC_CFG_EXTRA_PATH, "", 0), 0);
    assert_int_equal(bundle_Startup_51E8EB(), 0);
    g_bundle_runs = true;
}

void test_filio_StartZfilio(struct insane_filio_vtable *lower)
{
    static bool has_extension;

    /* ZFilio keeps its list of extensions for the whole program. It has .gz; the game adds .znm. */
    if (!has_extension)
    {
        assert_int_equal(zfilio_Configure_51E061(1, ".znm", 0), 0);
        has_extension = true;
    }

    assert_int_equal(zfilio_InitZFilioModule_51E020(&test_filio_Share, lower), 0);
    assert_int_equal(zfilio_Startup_51E11C(), 0);
    g_zfilio_runs = true;
}

void test_filio_StartCache(struct insane_filio_vtable *lower, int total_limit, int file_limit)
{
    assert_int_equal(cache_Configure_51FC36(1, total_limit, 2, file_limit, 0), 0);
    assert_int_equal(cache_InitCacheModule_51FBE0(&test_filio_Share, lower), 0);
    assert_int_equal(cache_Startup_51FCE7(), 0);
    g_cache_runs = true;
}

void test_filio_StartStdfile(struct insane_filio_vtable *lower)
{
    assert_int_equal(stdfile_InitStdfileModule_51D2A0(&test_filio_Share, lower), 0);
    assert_int_equal(stdfile_Startup_51D307(), 0);
    g_stdfile_runs = true;
}

void test_filio_StartStreamer(struct insane_filio_vtable *lower)
{
    assert_int_equal(streamer_InitStreamerModule_51D5F0(&test_filio_Share, lower), 0);
    assert_int_equal(streamer_Startup_51D657(), 0);
    g_streamer_runs = true;
}

void test_filio_StopLayers(void)
{
    if (g_streamer_runs)
    {
        streamer_Cleanup_51D6D4();
        streamer_Shutdown_51D631();
        g_streamer_runs = false;
    }

    if (g_stdfile_runs)
    {
        stdfile_Cleanup_51D349();
        stdfile_Shutdown_51D2E1();
        g_stdfile_runs = false;
    }

    if (g_cache_runs)
    {
        cache_Cleanup_51FDA4();
        cache_Shutdown_51FCB0();
        g_cache_runs = false;
    }

    if (g_zfilio_runs)
    {
        zfilio_Cleanup_51E1B5();
        zfilio_Shutdown_51E0F6();
        g_zfilio_runs = false;
    }

    if (g_bundle_runs)
    {
        bundle_Cleanup_51EBD3();
        bundle_Shutdown_51E8B4();
        g_bundle_runs = false;
    }
}
