/**
 * @file filio_session.c
 * @brief Starts the FILIO chain of the engine for a test (see filio_session.h).
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "filio_session.h"
#include "insane/bundle.h"
#include "insane/cache.h"
#include "insane/filio.h"
#include "insane/memory.h"
#include "insane/stdio.h"
#include "insane/streamer.h"
#include "insane/zfilio.h"
#include "lecshare/config.h"
#include "lecshare/lifecycle.h"
#include "modfilio/modfilio.h"

struct test_filio_events test_filio_Events;

static const char *const *g_folders;
static int g_folder_count;
static bool g_is_running;

/* Memory service */

static void *__cdecl memory_Alloc(int size, const char *file, int line)
{
    void *block = malloc((size_t)size);

    (void)file;
    (void)line;
    test_filio_Events.blocks += block != NULL;

    return block;
}

static void __cdecl memory_Free(void *block, const char *file, int line)
{
    (void)file;
    (void)line;
    test_filio_Events.blocks -= block != NULL;
    free(block);
}

static void *__cdecl memory_Realloc(void *block, int size, const char *file, int line)
{
    (void)file;
    (void)line;

    return realloc(block, (size_t)size);
}

static struct memory_buffers_vtable g_memory = {memory_Alloc, memory_Free, memory_Realloc};

/* lecshare removes spaces from the names of services in place, so they are arrays. */
static char g_memory_service[] = "MEMORY=test_memory";

static int __cdecl memory_Init(struct lec_share *share, int param)
{
    (void)param;

    return share->RegisterService_50BB16(g_memory_service, &g_memory);
}

/* The layer between bundle and stdio */

static struct lec_share *g_share;
static struct insane_filio_vtable *g_stdio;

static bool is_bundle_name(const char *path)
{
    if (strncmp(path, "DATA\\", 5) == 0)
    {
        path += 5;
    }

    return strncmp(path, "BUNDLE.", 7) == 0 && strlen(path) == 10 && strspn(path + 7, "0123456789") == 3;
}

static void *__cdecl folders_Open(const char *path, const char *mode)
{
    char full_path[1024];
    void *file = NULL;
    int i;

    if (strcmp(mode, "rb") != 0 || !is_bundle_name(path))
    {
        ++test_filio_Events.refused_opens;
        return NULL;
    }

    for (i = 0; i < g_folder_count && file == NULL; ++i)
    {
        snprintf(full_path, sizeof(full_path), "%s\\%s", g_folders[i], path);
        file = g_stdio->Open(full_path, mode);
    }

    test_filio_Events.open_files += file != NULL;

    return file;
}

static int __cdecl folders_Close(void *handle)
{
    --test_filio_Events.open_files;

    return g_stdio->Close(handle);
}

static int __cdecl folders_Read(void *handle, void *buffer, int size)
{
    ++test_filio_Events.reads;

    return g_stdio->Read(handle, buffer, size);
}

static int __cdecl folders_Write(void *handle, void *data, unsigned int size)
{
    (void)handle;
    (void)data;
    (void)size;

    return 0;
}

static int __cdecl folders_Tell(void *handle)
{
    return g_stdio->Tell(handle);
}

static int __cdecl folders_Seek(void *handle, int offset, int origin)
{
    return g_stdio->Seek(handle, offset, origin);
}

/* The last slot of the table: nothing is written, so there is nothing to flush. */
static int __cdecl folders_Flush(void *handle)
{
    (void)handle;

    return 0;
}

static struct insane_filio_vtable g_folders_filio = {
    folders_Open, folders_Close, folders_Read, folders_Write, folders_Tell, folders_Seek, folders_Flush,
};

static int __cdecl folders_Startup(void)
{
    g_stdio = g_share->GetService_50BC78("FILIO.chainto", "FILIO=insane_stdio");

    return g_stdio != NULL ? 0 : -1;
}

static void __cdecl folders_Cleanup(void)
{
    g_share->ReleaseService_50BDBD(g_stdio);
}

static struct lec_module_vtable g_folders_module = {NULL, NULL, folders_Startup, folders_Cleanup};
static char g_folders_module_service[] = "LECMODULE=test_folders";
static char g_folders_filio_service[] = "FILIO=test_folders";

static int __cdecl folders_Init(struct lec_share *share, int param)
{
    (void)param;
    g_share = share;
    share->RegisterService_50BB16(g_folders_module_service, &g_folders_module);

    return share->RegisterService_50BB16(g_folders_filio_service, &g_folders_filio);
}

/* Session */

static int __cdecl refuse_disk(int disk, int attempt)
{
    (void)disk;
    (void)attempt;
    ++test_filio_Events.disk_requests;

    return 1;
}

static int count_message(const char *format, ...)
{
    test_filio_Events.invalid_bundles += strstr(format, "Invalid Bundle file found") != NULL;

    return 0;
}

typedef int(__cdecl *module_init)(struct lec_share *share, int param);

/* The rows of the game's module table for these modules, with the layer of the test below bundle. */
static struct lec_module_def g_modules[] = {
    {memory_Init, 0},
    {(module_init)stdio_InitStdioModule_520A20, 0},
    {folders_Init, 0},
    {(module_init)modfilio_Init, (int)(intptr_t)"FILIO=insane_bundle"},
    {(module_init)cache_InitCacheModule_51FBE0, (int)(intptr_t)"FILIO=modfilio"},
    {(module_init)bundle_InitBundleModule_51E6D8, (int)(intptr_t)"FILIO=test_folders"},
    {(module_init)zfilio_InitZFilioModule_51E020, (int)(intptr_t)"FILIO=modfilio"},
    {(module_init)streamer_InitStreamerModule_51D5F0, (int)(intptr_t)"FILIO=insane_zfilio"},
    {NULL, 0},
};

bool test_filio_StartSession(const char *const *folders, int folder_count)
{
    static bool has_extension;

    memset(&test_filio_Events, 0, sizeof(test_filio_Events));
    g_folders = folders;
    g_folder_count = folder_count;
    lec_Initialize_50B720(count_message, g_modules, NULL, NULL);

    /* The settings of the game. The folder of the data is relative here: the layer of the test completes it. */
    bundle_SetConfig_51E765(LEC_CFG_DATA_PATH, "\\scoundrel\\data\\fett\\", LEC_CFG_DISK_SWAP_CALLBACK, refuse_disk,
                            LEC_CFG_ADD_CONFIG_STRING, "DATA\\", 0);

    /* ZFilio keeps its list of extensions for the whole program. */
    if (!has_extension)
    {
        zfilio_Configure_51E061(1, ".znm", 0);
        has_extension = true;
    }

    g_is_running = lec_Startup_50B840() == 0;

    if (!g_is_running)
    {
        lec_Shutdown_50B79C();
    }

    return g_is_running;
}

void test_filio_StopSession(void)
{
    if (!g_is_running)
    {
        return;
    }

    lec_Cleanup_50B93D();
    lec_Shutdown_50B79C();
    g_is_running = false;
}
