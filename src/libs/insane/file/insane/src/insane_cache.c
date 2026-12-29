/**
 * @file insane_cache.c
 * @brief Cache layer of FILIO: keeps files opened for reading in memory.
 *
 * Every handle is in cache_HandleList_6B9088, every file in memory in cache_FileList_6B90A0. The files in use are at the
 * front of that list, the unused ones behind them, newest first. Files are dropped from the end of the list, up to the
 * first one in use.
 *
 * Source file of the original: CACHE.C.
 */

#include <stdarg.h>
#include <string.h>

#include "insane/cache.h"
#include "insane/services.h"
#include "internal/insane_cache_internal.h"
#include "internal/insane_memory_internal.h"

/* ------------------------------------------------------------------ */
/*  Texts                                                              */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_CACHE[] = "LECMODULE=insane_cache";
static char DEBUG_INSANE_CACHE[] = "DEBUG=insane_cache";
static char FILIO_INSANE_CACHE[] = "FILIO=insane_cache";

static char FILIO_CHAINTO[] = "FILIO.chainto";
static char MEMORY_BUFFERS[] = "MEMORY.buffers";
static char VIRTHERC_DEBUG[] = "VIRTHERC.debug";

static const char CACHE_MODULE_CANNOT_ALLOCATE_FILIO_SERVICES[] = "Cache Module: Cannot allocate filio services.";
static const char CACHE_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES[] = "Cache Module: Cannot allocate memory services.";

static const char CACHE_PRE_DISK_SWAP[] = "$CACHE_PRE_DISK_SWAP$";

/* Source file and line numbers of the original, for the memory service. */
static const char CACHE_C[] = "D:\\Scoundrel\\Libs\\insane\\source\\FILE\\Cache.c";

static char OPEN_S_MODE_S_RETURN_LX[] = "Open %s mode '%s' return %lx\n";
static char CLOSE_LX[] = "Close %lx\n";
static char CACHED_FILES[] = "Cached Files:\n\n";
static char ELLIPSIS[] = "...\n";
static char D_D_S[] = "   (%2d) %7d - %s\n";
static char TOTAL_USED_LD[] = "\nTotal Used:      %ld\n";
static char TOTAL_AVAILABLE_LD[] = "Total Available:   %ld\n";
static char MAXIMUM_FILE_SIZE_LD[] = "Maximum File size: %ld\n";

static char FILE_CACHE[] = "File Cache";
static char INSANE_FILE_CACHING_DEBUG[] = "Insane File-caching Debug.";
static char THE_DEBUGGING_INTERFACE[] = "The debugging interface for the Insance file-caching system.";

/* ------------------------------------------------------------------ */
/*  State                                                              */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable *cache_MemoryService_6B9078;
struct lec_share *cache_Share_6B9080;
struct insane_filio_vtable *cache_FilioService_6B9098;
struct virtherc_vtable *cache_DebugService_6B90B0;
void *cache_Config_6B90B4;

struct list_head cache_HandleList_6B9088;
struct list_head cache_FileList_6B90A0;

int cache_TotalCached_6B907C;
int cache_DebugFlags_6B90B8;
int cache_MaxFileSize_634C84 = 2000000;
int cache_MaxCacheSize_634C80 = 5000000;

char cache_EmptyString_6B90BC[4];

/* ------------------------------------------------------------------ */
/*  Tables                                                             */
/* ------------------------------------------------------------------ */

struct lec_module_vtable cache_ModuleVtable_634C88 = {
    &cache_InitCacheModule_51FBE0,
    &cache_Shutdown_51FCB0,
    &cache_Startup_51FCE7,
    (void(__cdecl *)(void)) & cache_Cleanup_51FDA4,
};

struct insane_filio_vtable cache_FilioVtable_634C98 = {
    &cache_Open_51FE07,  (int(__cdecl *)(void *)) & cache_Close_5202F1,
    &cache_Read_52043F,  &cache_Write_520678,
    &cache_Tell_5206AD,  &cache_Seek_5206EB,
    &cache_Flush_52079C,
};

struct cache_debug_vtable cache_DebugVtable_634CB8 = {
    &cache_DebugGetInfo_52089A,
    &cache_DebugSetFlags_5208D6,
    &cache_DebugGetFlags_5208E3,
};

/* ------------------------------------------------------------------ */
/*  Module                                                             */
/* ------------------------------------------------------------------ */

int __cdecl cache_InitCacheModule_51FBE0(struct lec_share *share, void *param)
{
    cache_Share_6B9080 = share;
    cache_Config_6B90B4 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_CACHE, &cache_ModuleVtable_634C88);
    cache_Share_6B9080->RegisterService_50BB16(DEBUG_INSANE_CACHE, &cache_DebugVtable_634CB8);
    cache_Share_6B9080->RegisterService_50BB16(FILIO_INSANE_CACHE, &cache_FilioVtable_634C98);

    return 0;
}

int __cdecl cache_Configure_51FC36(int key, ...)
{
    va_list ap;

    va_start(ap, key);

    while (key)
    {
        if (key == 1)
        {
            cache_MaxCacheSize_634C80 = va_arg(ap, int);
        }
        else if (key == 2)
        {
            cache_MaxFileSize_634C84 = va_arg(ap, int);
        }
        else
        {
            va_end(ap);
            return -1;
        }

        key = va_arg(ap, int);
    }

    va_end(ap);

    return 0;
}

int __cdecl cache_Shutdown_51FCB0(void)
{
    cache_Share_6B9080->UnregisterService_50BBDE(FILIO_INSANE_CACHE);
    cache_Share_6B9080->UnregisterService_50BBDE(DEBUG_INSANE_CACHE);

    return cache_Share_6B9080->UnregisterService_50BBDE(LECMODULE_INSANE_CACHE);
}

int __cdecl cache_Startup_51FCE7(void)
{
    cache_FilioService_6B9098 =
        (struct insane_filio_vtable *)cache_Share_6B9080->GetService_50BC78(FILIO_CHAINTO, cache_Config_6B90B4);
    cache_MemoryService_6B9078 =
        (struct memory_buffers_vtable *)cache_Share_6B9080->GetService_50BC78(MEMORY_BUFFERS, cache_Config_6B90B4);
    cache_DebugService_6B90B0 =
        (struct virtherc_vtable *)cache_Share_6B9080->GetService_50BC78(VIRTHERC_DEBUG, cache_Config_6B90B4);

    if (!cache_FilioService_6B9098)
    {
        cache_Share_6B9080->Printf_50C66C(CACHE_MODULE_CANNOT_ALLOCATE_FILIO_SERVICES);
        return -1;
    }

    if (!cache_MemoryService_6B9078)
    {
        cache_Share_6B9080->Printf_50C66C(CACHE_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES);
        return -1;
    }

    list_Init_550A90(&cache_FileList_6B90A0);
    list_Init_550A90(&cache_HandleList_6B9088);
    cache_TotalCached_6B907C = 0;

    return 0;
}

int __cdecl cache_Cleanup_51FDA4(void)
{
    struct cache_handle *handle;

    /* In an empty list the last node is the head itself. */
    while (cache_FileList_6B90A0.last != (struct list_node *)&cache_FileList_6B90A0)
    {
        cache_CloseFile_5207F6((struct cache_file_entry *)cache_FileList_6B90A0.last);
    }

    while (cache_HandleList_6B9088.last != (struct list_node *)&cache_HandleList_6B9088)
    {
        handle = (struct cache_handle *)cache_HandleList_6B9088.last;

        /* Guard: a file that is not in memory is closed in the next layer. */
        if (handle->fileHandle)
        {
            cache_FilioService_6B9098->Close(handle->fileHandle);
        }

        cache_FreeData_5207BE(handle);
    }

    /* Guard: the debug service is released too. */
    if (cache_DebugService_6B90B0)
    {
        cache_Share_6B9080->ReleaseService_50BDBD(cache_DebugService_6B90B0);
        cache_DebugService_6B90B0 = NULL;
    }

    cache_Share_6B9080->ReleaseService_50BDBD(cache_FilioService_6B9098);

    return cache_Share_6B9080->ReleaseService_50BDBD(cache_MemoryService_6B9078);
}

/* ------------------------------------------------------------------ */
/*  List of files                                                      */
/* ------------------------------------------------------------------ */

/* The node behind the last file. */
static struct list_node *cache_GetFileListEnd(void)
{
    return (struct list_node *)&cache_FileList_6B90A0.last;
}

/* Closes the unused file that was closed longest ago; returns 0 when no file is unused. */
static int cache_DropOldestFile(void)
{
    struct cache_file_entry *file = (struct cache_file_entry *)cache_FileList_6B90A0.last;

    if (&file->node == (struct list_node *)&cache_FileList_6B90A0 || file->refCount != 0)
    {
        return 0;
    }

    cache_CloseFile_5207F6(file);

    return 1;
}

/* Serves the command $CACHE_PRE_DISK_SWAP$. */
static void cache_PrepareDiskSwap(void)
{
    struct list_node *node;

    while (cache_DropOldestFile())
    {
    }

    /* The files left are in use and go at their last close. */
    for (node = cache_FileList_6B90A0.first; node != cache_GetFileListEnd(); node = node->next)
    {
        ((struct cache_file_entry *)node)->dirtyFlag = 1;
    }
}

/* Finds a file in memory by its path, ignoring case. */
static struct cache_file_entry *cache_FindFile(const char *path)
{
    struct list_node *node;

    for (node = cache_FileList_6B90A0.first; node != cache_GetFileListEnd(); node = node->next)
    {
        if (!_stricmp(path, ((struct cache_file_entry *)node)->path))
        {
            return (struct cache_file_entry *)node;
        }
    }

    return NULL;
}

/* ------------------------------------------------------------------ */
/*  Open and Close                                                     */
/* ------------------------------------------------------------------ */

/* Port change: a "+" at any place of the mode means writing. The original finds it only as the third character. */
static int cache_IsReadOnlyMode(const char *mode)
{
    return (*mode == 'r' || *mode == 'R') && !strchr(mode, '+');
}

static int cache_IsTextMode(const char *mode)
{
    return *mode && (mode[1] == 't' || mode[1] == 'T');
}

/* Tells whether a file is open for writing, under any path. */
static int cache_IsWriting(void)
{
    struct list_node *node;

    for (node = cache_HandleList_6B9088.first; node != (struct list_node *)&cache_HandleList_6B9088.last;
         node = node->next)
    {
        if (!((struct cache_handle *)node)->readOnly)
        {
            return 1;
        }
    }

    return 0;
}

/* Gives the length of a file of the next layer and leaves its position at 0; negative on an error. */
static int cache_MeasureFile(void *fileHandle)
{
    int fileSize = -1;

    if (cache_FilioService_6B9098->Seek(fileHandle, 0, 2) >= 0)
    {
        fileSize = cache_FilioService_6B9098->Tell(fileHandle);
    }

    if (cache_FilioService_6B9098->Seek(fileHandle, 0, 0) < 0)
    {
        return -1;
    }

    return fileSize;
}

/* Makes room for @p size bytes, as far as unused files allow; returns 0 when they do not fit. */
static int cache_MakeRoom(int size)
{
    while (size + cache_TotalCached_6B907C > cache_MaxCacheSize_634C80 && cache_DropOldestFile())
    {
    }

    return size + cache_TotalCached_6B907C <= cache_MaxCacheSize_634C80;
}

/* Lets the cache keep the file that @p handle has open in the next layer. A file that does not fit stays with the
 * handle, and its reads go to the next layer. */
static void cache_KeepFile(struct cache_handle *handle, const char *path)
{
    struct cache_file_entry *file;
    int fileSize;
    int pageCount;

    /* Guard: a path that does not fit is not kept. Nor is a file while one is open for writing: it may be the same
     * file, and its content would stay as it is now. */
    if (strlen(path) >= CACHE_PATH_SIZE || cache_IsWriting())
    {
        return;
    }

    fileSize = cache_MeasureFile(handle->fileHandle);

    /* Guard: a file of unknown length is not kept. */
    if (fileSize < 0 || fileSize >= cache_MaxFileSize_634C84 || !cache_MakeRoom(fileSize))
    {
        return;
    }

    /* One block: the header, a flag for each page, and the content. */
    pageCount = (fileSize + CACHE_PAGE_SIZE - 1) / CACHE_PAGE_SIZE;
    file = (struct cache_file_entry *)cache_MemoryService_6B9078->Alloc_55032D(
        (int)sizeof(struct cache_file_entry) + pageCount + fileSize, CACHE_C, 404);

    if (!file)
    {
        return;
    }

    list_Insert_550ABD(&file->node, (struct list_node *)&cache_FileList_6B90A0, 0);
    strcpy(file->path, path);
    file->dataPtr = &file->pageFlags[pageCount];
    file->fileSize = fileSize;
    file->pageCount = pageCount;
    file->refCount = 1;
    file->fileHandle = handle->fileHandle;
    file->dirtyFlag = 0;
    memset(file->pageFlags, 0, (size_t)pageCount);
    cache_TotalCached_6B907C += fileSize;

    handle->cacheEntry = file;
    handle->fileHandle = NULL;
}

/* Opens @p file again when pages are missing and it has no handle in the next layer; returns 0 on an error. */
static int cache_ReopenFile(struct cache_file_entry *file, const char *path, const char *mode)
{
    if (!file->fileHandle && memchr(file->pageFlags, 0, (size_t)file->pageCount))
    {
        file->fileHandle = cache_FilioService_6B9098->Open(path, mode);
        return file->fileHandle != NULL;
    }

    return 1;
}

/* Gives @p handle a file in memory, or a handle of the next layer; returns 0 when the file cannot be opened. */
static int cache_OpenFile(struct cache_handle *handle, const char *path, const char *mode)
{
    struct cache_file_entry *file = cache_FindFile(path);
    int isKept = handle->readOnly && !cache_IsTextMode(mode);

    if (file && isKept)
    {
        /* Guard: a file that cannot be opened again stays among the unused ones. */
        if (!cache_ReopenFile(file, path, mode))
        {
            return 0;
        }

        list_Unlink_550B29(&file->node);
        list_Insert_550ABD(&file->node, (struct list_node *)&cache_FileList_6B90A0, 0);
        handle->cacheEntry = file;
        ++file->refCount;

        return 1;
    }

    if (file)
    {
        /* A file in use is not opened past the cache. An unused one is dropped, as it may be written now. */
        if (file->refCount)
        {
            return 0;
        }

        cache_CloseFile_5207F6(file);
    }

    handle->fileHandle = cache_FilioService_6B9098->Open(path, mode);

    if (!handle->fileHandle)
    {
        return 0;
    }

    if (isKept)
    {
        cache_KeepFile(handle, path);
    }

    return 1;
}

void *__cdecl cache_Open_51FE07(const char *path, const char *mode)
{
    struct cache_handle *handle;

    if (!strcmp(path, CACHE_PRE_DISK_SWAP))
    {
        cache_PrepareDiskSwap();
        return NULL;
    }

    handle = (struct cache_handle *)cache_MemoryService_6B9078->Alloc_55032D((int)sizeof(*handle), CACHE_C, 282);

    if (!handle)
    {
        return NULL;
    }

    list_Insert_550ABD(&handle->node, (struct list_node *)&cache_HandleList_6B9088, 0);
    handle->readOnly = cache_IsReadOnlyMode(mode);
    handle->cacheEntry = NULL;
    handle->seekPos = 0;
    handle->fileHandle = NULL;

    if (!cache_OpenFile(handle, path, mode))
    {
        cache_FreeData_5207BE(handle);
        return NULL;
    }

    cache_DebugDump_5208ED();

    if (cache_DebugService_6B90B0 && (cache_DebugFlags_6B90B8 & 0x80000) != 0)
    {
        cache_DebugService_6B90B0->Printf_5B8A7E(OPEN_S_MODE_S_RETURN_LX, path, mode, handle);
    }

    return handle;
}

/* Ends one use of @p file. After the last one the file has no handle in the next layer and joins the unused files, or
 * goes when a disk swap was announced. */
static void cache_ReleaseFile(struct cache_file_entry *file)
{
    struct list_node *node;

    if (--file->refCount)
    {
        return;
    }

    if (file->fileHandle)
    {
        cache_FilioService_6B9098->Close(file->fileHandle);
        file->fileHandle = NULL;
    }

    if (file->dirtyFlag)
    {
        cache_CloseFile_5207F6(file);
        return;
    }

    /* The file becomes the first of the unused ones. */
    list_Unlink_550B29(&file->node);
    node = cache_FileList_6B90A0.first;

    while (node != cache_GetFileListEnd() && ((struct cache_file_entry *)node)->refCount)
    {
        node = node->next;
    }

    list_Insert_550ABD(&file->node, node, 1);
}

void __cdecl cache_Close_5202F1(void *handle)
{
    struct cache_handle *entry = (struct cache_handle *)handle;

    if (entry->cacheEntry)
    {
        cache_ReleaseFile(entry->cacheEntry);
    }
    else if (entry->fileHandle)
    {
        cache_FilioService_6B9098->Close(entry->fileHandle);
    }

    cache_FreeData_5207BE(entry);
    cache_DebugDump_5208ED();

    if (cache_DebugService_6B90B0 && (cache_DebugFlags_6B90B8 & 0x80000) != 0)
    {
        cache_DebugService_6B90B0->Printf_5B8A7E(CLOSE_LX, handle);
    }
}

/* ------------------------------------------------------------------ */
/*  Read, Write, Tell, Seek and Flush                                  */
/* ------------------------------------------------------------------ */

/* Loads the pages of @p size bytes at @p position that are missing. Loaded pages are left out at both ends only: those
 * between missing ones are read again. Returns how many of the bytes are loaded, from the position on. */
static int cache_LoadPages(struct cache_file_entry *file, int position, int size)
{
    int firstPage = position / CACHE_PAGE_SIZE;
    int lastPage = (position + size - 1) / CACHE_PAGE_SIZE;
    int start;
    int length;
    int loaded = 0;

    while (firstPage <= lastPage && file->pageFlags[firstPage])
    {
        ++firstPage;
    }

    while (firstPage <= lastPage && file->pageFlags[lastPage])
    {
        --lastPage;
    }

    if (firstPage > lastPage)
    {
        return size;
    }

    /* The last page of the file may be shorter. */
    start = firstPage * CACHE_PAGE_SIZE;
    length = (lastPage < file->pageCount - 1 ? (lastPage + 1) * CACHE_PAGE_SIZE : file->fileSize) - start;

    /* Guard: after a failed seek nothing is read. */
    if (file->fileHandle && cache_FilioService_6B9098->Seek(file->fileHandle, start, 0) >= 0)
    {
        loaded = cache_FilioService_6B9098->Read(file->fileHandle, file->dataPtr + start, length);
    }

    if (loaded >= length)
    {
        memset(&file->pageFlags[firstPage], 1, (size_t)(lastPage - firstPage + 1));
        return size;
    }

    /* Guard: after a short read only the complete pages count as loaded, and the next read tries again. */
    if (loaded < 0)
    {
        loaded = 0;
    }

    memset(&file->pageFlags[firstPage], 1, (size_t)(loaded / CACHE_PAGE_SIZE));

    if (start + loaded <= position)
    {
        return 0;
    }

    return start + loaded - position < size ? start + loaded - position : size;
}

int __cdecl cache_Read_52043F(void *handle, void *buffer, int size)
{
    struct cache_handle *entry = (struct cache_handle *)handle;
    struct cache_file_entry *file = entry->cacheEntry;

    if (!file)
    {
        return entry->fileHandle ? cache_FilioService_6B9098->Read(entry->fileHandle, buffer, size) : 0;
    }

    /* Guard: compared without a sum, which a large size would overflow. */
    if (size > file->fileSize - entry->seekPos)
    {
        size = file->fileSize - entry->seekPos;
    }

    if (size <= 0)
    {
        return 0;
    }

    size = cache_LoadPages(file, entry->seekPos, size);
    memcpy(buffer, file->dataPtr + entry->seekPos, (size_t)size);
    entry->seekPos += size;

    return size;
}

int __cdecl cache_Write_520678(void *handle, void *data, unsigned int size)
{
    struct cache_handle *entry = (struct cache_handle *)handle;

    return entry->fileHandle ? cache_FilioService_6B9098->Write(entry->fileHandle, data, size) : 0;
}

int __cdecl cache_Tell_5206AD(void *handle)
{
    struct cache_handle *entry = (struct cache_handle *)handle;

    if (entry->cacheEntry)
    {
        return entry->seekPos;
    }

    return entry->fileHandle ? cache_FilioService_6B9098->Tell(entry->fileHandle) : 0;
}

int __cdecl cache_Seek_5206EB(void *handle, int offset, int origin)
{
    struct cache_handle *entry = (struct cache_handle *)handle;
    int base;

    if (!entry->cacheEntry)
    {
        return cache_FilioService_6B9098->Seek(entry->fileHandle, offset, origin);
    }

    switch (origin)
    {
        case 0:
            base = 0;
            break;
        case 1:
            base = entry->seekPos;
            break;
        case 2:
            base = entry->cacheEntry->fileSize;
            break;
        default:
            base = entry->seekPos;
            offset = 0;
            break;
    }

    /* Guard: compared without a sum, which a large offset would overflow. */
    if (offset > entry->cacheEntry->fileSize - base)
    {
        entry->seekPos = entry->cacheEntry->fileSize;
    }
    else if (offset < -base)
    {
        entry->seekPos = 0;
    }
    else
    {
        entry->seekPos = base + offset;
    }

    /* Port change: the original returns the position. */
    return 0;
}

int __cdecl cache_Flush_52079C(void *handle)
{
    struct cache_handle *entry = (struct cache_handle *)handle;

    if (!entry->cacheEntry)
    {
        return cache_FilioService_6B9098->Flush(entry->fileHandle);
    }

    /* Port change: the original returns a pointer value. */
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Release of handles and files                                       */
/* ------------------------------------------------------------------ */

void __cdecl cache_FreeData_5207BE(struct cache_handle *handle)
{
    list_Unlink_550B29(&handle->node);
    cache_MemoryService_6B9078->Free_550477(handle, CACHE_C, 659);
}

void __cdecl cache_CloseFile_5207F6(struct cache_file_entry *file)
{
    struct list_node *node;

    for (node = cache_HandleList_6B9088.first; node != (struct list_node *)&cache_HandleList_6B9088.last;
         node = node->next)
    {
        if (((struct cache_handle *)node)->cacheEntry == file)
        {
            ((struct cache_handle *)node)->cacheEntry = NULL;
        }
    }

    if (file->fileHandle)
    {
        cache_FilioService_6B9098->Close(file->fileHandle);
    }

    cache_TotalCached_6B907C -= file->fileSize;
    list_Unlink_550B29(&file->node);
    cache_MemoryService_6B9078->Free_550477(file, CACHE_C, 692);
}

/* ------------------------------------------------------------------ */
/*  Debug service                                                      */
/* ------------------------------------------------------------------ */

char *__cdecl cache_DebugGetInfo_52089A(int infoType)
{
    switch (infoType)
    {
        case 0:
            return FILE_CACHE;
        case 1:
            return INSANE_FILE_CACHING_DEBUG;
        case 2:
            return THE_DEBUGGING_INTERFACE;
        default:
            return cache_EmptyString_6B90BC;
    }
}

int __cdecl cache_DebugSetFlags_5208D6(int flags)
{
    cache_DebugFlags_6B90B8 = flags;

    return flags;
}

int __cdecl cache_DebugGetFlags_5208E3(void)
{
    return cache_DebugFlags_6B90B8;
}

void __cdecl cache_DebugDump_5208ED(void)
{
    struct list_node *node;
    const struct cache_file_entry *file;
    int rows;
    int width;

    if (!cache_DebugService_6B90B0 || (cache_DebugFlags_6B90B8 & 0xC0000000) == 0)
    {
        return;
    }

    rows = cache_DebugService_6B90B0->GetHeight_5B8C13();
    width = cache_DebugService_6B90B0->GetWidth_5B8C20();
    cache_DebugService_6B90B0->DrawBox_5B8BE8(0, 0, width, rows, ' ');
    cache_DebugService_6B90B0->SetCursor_5B89A6(0, 0);
    cache_DebugService_6B90B0->Printf_5B8A7E(CACHED_FILES);

    for (node = cache_FileList_6B90A0.first; node != cache_GetFileListEnd(); node = node->next)
    {
        /* The last rows are for the totals. */
        if (rows-- < 8)
        {
            cache_DebugService_6B90B0->Printf_5B8A7E(ELLIPSIS);
            break;
        }

        file = (const struct cache_file_entry *)node;
        cache_DebugService_6B90B0->Printf_5B8A7E(D_D_S, file->refCount, file->fileSize, file->path);
    }

    cache_DebugService_6B90B0->Printf_5B8A7E(TOTAL_USED_LD, cache_TotalCached_6B907C);
    cache_DebugService_6B90B0->Printf_5B8A7E(TOTAL_AVAILABLE_LD, cache_MaxCacheSize_634C80);
    cache_DebugService_6B90B0->Printf_5B8A7E(MAXIMUM_FILE_SIZE_LD, cache_MaxFileSize_634C84);
}
