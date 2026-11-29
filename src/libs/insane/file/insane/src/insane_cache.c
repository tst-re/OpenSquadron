/**
 * @file insane_cache.c
 * @brief INSANE Cache module -- in-memory read cache wrapping a lower
 *        FILIO layer. Registers LECMODULE=insane_cache +
 *        DEBUG=insane_cache + FILIO=insane_cache.
 *
 * Original source file: CACHE.C (alloc-site literal
 * "D:\\Scoundrel\\Libs\\insane\\source\\FILE\\Cache.c" confirms).
 *
 * Faithful-port quirks preserved verbatim:
 *   - MSVC 6 per-function literal pool: 2x "LECMODULE=insane_cache"
 *     (0x634CC4, 0x634D2C), 2x "DEBUG=insane_cache" (0x634CDC,
 *     0x634D18), 2x "FILIO=insane_cache" in module body (0x634CF0,
 *     0x634D04), 2x "$CACHE_PRE_DISK_SWAP$" (0x60DD24, 0x634DD4),
 *     4x alloc-site "Cache.c" path (0x634DEC/0x634E1C/0x634E78/0x634EA8).
 *     Folded in port; path literals collapsed to one constant.
 *   - cache_Cleanup returns int even though the vtable slot type is
 *     void -- caller ignores eax; cast at vtable init to match.
 *   - Vtable slot 6 is Flush (the generic filio vtable names it GetSize).
 *     cache_Flush_52079C has no return statement on its cached path, so the
 *     caller receives the cache_data_entry pointer cast to int. Latent because
 *     no caller reads a size through this slot.
 *   - The debug VIRTHERC.debug vtable is accessed beyond the 4-ptr
 *     record that the decompiler recovered (cache_DebugDump reads
 *     ((void **)service)[5..7]). Port keeps this as a ((void **)service)[N]
 *     cast.
 *   - The $CACHE_PRE_DISK_SWAP$ special path short-circuits cache_Open
 *     to evict all refCount==0 cache entries and mark the remaining
 *     ones dirty. Preserved verbatim.
 *   - Module requests "FILIO.chainto" (not "FILIO" type prefix).
 *     LecShare resolves via config-driven alias.
 *   - Memory alloc service is "MEMORY.buffers" (not "MEMORY.workspace"
 *     like the streamer).
 *   - cache_Configure_51FC36 has no caller in the binary.
 */

#include <stdarg.h>
#include <string.h>

#include "insane/cache.h"
#include "insane/services.h"  /* struct virtherc_vtable */
#include "internal/insane_cache_internal.h"
#include "internal/insane_memory_internal.h"

/* ------------------------------------------------------------------ */
/*  Service-name literals (folded duplicates).                         */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_CACHE[] = "LECMODULE=insane_cache";
static char DEBUG_INSANE_CACHE[]     = "DEBUG=insane_cache";
static char FILIO_INSANE_CACHE[]     = "FILIO=insane_cache";

static char FILIO_CHAINTO[]          = "FILIO.chainto";
static char MEMORY_BUFFERS[]         = "MEMORY.buffers";
static char VIRTHERC_DEBUG[]         = "VIRTHERC.debug";

static const char CACHE_MODULE_CANNOT_ALLOCATE_FILIO_SERVICES[] =
    "Cache Module: Cannot allocate filio services.";
static const char CACHE_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES[] =
    "Cache Module: Cannot allocate memory services.";

static const char CACHE_PRE_DISK_SWAP[] = "$CACHE_PRE_DISK_SWAP$";

static const char CACHE_C[] =
    "D:\\Scoundrel\\Libs\\insane\\source\\FILE\\Cache.c";

/* Debug-mode format strings (used by cache_Open / cache_Close trace +
 * cache_DebugDump). */
static char OPEN_S_MODE_S_RETURN_LX[]       = "Open %s mode '%s' return %lx\n";
static char CLOSE_LX[]                      = "Close %lx\n";
static char CACHED_FILES[]                  = "Cached Files:\n\n";
static char ELLIPSIS[]                      = "...\n";
static char D_D_S[]                         = "   (%2d) %7d - %s\n";
static char TOTAL_USED_LD[]                 = "\nTotal Used:      %ld\n";
static char TOTAL_AVAILABLE_LD[]            = "Total Available:   %ld\n";
static char MAXIMUM_FILE_SIZE_LD[]          = "Maximum File size: %ld\n";

/* Debug vtable info strings (returned by cache_DebugGetInfo). */
static char FILE_CACHE[]                          = "File Cache";
static char INSANE_FILE_CACHING_DEBUG[]           = "Insane File-caching Debug.";
static char THE_DEBUGGING_INTERFACE[]             =
    "The debugging interface for the Insance file-caching system.";

/* ------------------------------------------------------------------ */
/*  Module-scope globals.                                              */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable    *cache_MemoryService_6B9078;
struct lec_share                *cache_Share_6B9080;
struct insane_filio_vtable      *cache_FilioService_6B9098;
struct virtherc_vtable    *cache_DebugService_6B90B0;
void                            *cache_Config_6B90B4;

struct list_head  cache_CachedDataList_6B9088;
struct list_head  cache_OpenFileList_6B90A0;

int                              cache_TotalCached_6B907C;
int                              cache_DebugFlags_6B90B8;
int                              cache_MaxFileSize_634C84  = 2000000;
int                              cache_MaxCacheSize_634C80 = 5000000;

char                             cache_EmptyString_6B90BC[4];

/* ------------------------------------------------------------------ */
/*  Vtables.                                                           */
/* ------------------------------------------------------------------ */

/** Original: cache_ModuleVtable (CACHE.C @ 0x634C88). */
struct lec_module_vtable cache_ModuleVtable_634C88 = {
    &cache_InitCacheModule_51FBE0,
    &cache_Shutdown_51FCB0,
    &cache_Startup_51FCE7,
    (void (__cdecl *)(void))&cache_Cleanup_51FDA4   /* int-returning body, void slot type */
};

/** Original: cache_FilioVtable (CACHE.C @ 0x634C98). 7-slot FILIO ABI.
 *  Field-name casts match the signatures the binary emits;
 *  insane_filio_vtable declares handle as @c void* whereas the cache
 *  implementations take @c cache_data_entry*, so slot initialisers
 *  require a function-pointer cast. */
struct insane_filio_vtable cache_FilioVtable_634C98 = {
    (void *(__cdecl *)(const char *, const char *))                           &cache_Open_51FE07,
    (int   (__cdecl *)(void *))                                &cache_Close_5202F1,
    (int   (__cdecl *)(void *, void *, int))                   &cache_Read_52043F,
    (int   (__cdecl *)(void *, void *, unsigned int))          &cache_Write_520678,
    (int   (__cdecl *)(void *))                                &cache_Tell_5206AD,
    (int   (__cdecl *)(void *, int, int))                      &cache_Seek_5206EB,
    (int   (__cdecl *)(void *))                                &cache_Flush_52079C
};

/** Original: cache_DebugVtable (CACHE.C @ 0x634CB8). */
struct cache_debug_vtable cache_DebugVtable_634CB8 = {
    &cache_DebugGetInfo_52089A,
    &cache_DebugSetFlags_5208D6,
    &cache_DebugGetFlags_5208E3
};

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl cache_InitCacheModule_51FBE0(struct lec_share *share, void *param) {
    cache_Share_6B9080 = share;
    cache_Config_6B90B4 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_CACHE, &cache_ModuleVtable_634C88);
    cache_Share_6B9080->RegisterService_50BB16(DEBUG_INSANE_CACHE, &cache_DebugVtable_634CB8);
    cache_Share_6B9080->RegisterService_50BB16(FILIO_INSANE_CACHE, &cache_FilioVtable_634C98);
    return 0;
}

int __cdecl cache_Configure_51FC36(int key, ...) {
    va_list ap;

    va_start(ap, key);
    while (key) {
        if (key == 1) {
            cache_MaxCacheSize_634C80 = va_arg(ap, int);
        }
        else if (key == 2) {
            cache_MaxFileSize_634C84 = va_arg(ap, int);
        }
        else {
            va_end(ap);
            return -1;
        }
        key = va_arg(ap, int);
    }
    va_end(ap);
    return 0;
}

int __cdecl cache_Shutdown_51FCB0(void) {
    cache_Share_6B9080->UnregisterService_50BBDE(FILIO_INSANE_CACHE);
    cache_Share_6B9080->UnregisterService_50BBDE(DEBUG_INSANE_CACHE);
    return cache_Share_6B9080->UnregisterService_50BBDE(LECMODULE_INSANE_CACHE);
}

int __cdecl cache_Startup_51FCE7(void) {
    cache_FilioService_6B9098 = (struct insane_filio_vtable *)
        cache_Share_6B9080->GetService_50BC78(FILIO_CHAINTO, cache_Config_6B90B4);
    cache_MemoryService_6B9078 = (struct memory_buffers_vtable *)
        cache_Share_6B9080->GetService_50BC78(MEMORY_BUFFERS, cache_Config_6B90B4);
    cache_DebugService_6B90B0 = (struct virtherc_vtable *)
        cache_Share_6B9080->GetService_50BC78(VIRTHERC_DEBUG, cache_Config_6B90B4);

    if (!cache_FilioService_6B9098) {
        cache_Share_6B9080->Printf_50C66C(CACHE_MODULE_CANNOT_ALLOCATE_FILIO_SERVICES);
        return -1;
    }
    if (!cache_MemoryService_6B9078) {
        cache_Share_6B9080->Printf_50C66C(CACHE_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES);
        return -1;
    }
    list_Init_550A90(&cache_OpenFileList_6B90A0);
    list_Init_550A90(&cache_CachedDataList_6B9088);
    cache_TotalCached_6B907C = 0;
    return 0;
}

int __cdecl cache_Cleanup_51FDA4(void) {
    /* loop while the list is not empty (an empty list has last == &list) */
    while ((struct list_head *)cache_OpenFileList_6B90A0.last
           != &cache_OpenFileList_6B90A0) {
        cache_CloseFile_5207F6((struct cache_file_entry *)cache_OpenFileList_6B90A0.last);
    }
    while ((struct list_head *)cache_CachedDataList_6B9088.last
           != &cache_CachedDataList_6B9088) {
        cache_FreeData_5207BE((struct cache_data_entry *)cache_CachedDataList_6B9088.last);
    }
    cache_Share_6B9080->ReleaseService_50BDBD(cache_FilioService_6B9098);
    return cache_Share_6B9080->ReleaseService_50BDBD(cache_MemoryService_6B9078);
}

/* ------------------------------------------------------------------ */
/*  FILIO vtable -- Open                                                */
/* ------------------------------------------------------------------ */

struct cache_data_entry *__cdecl cache_Open_51FE07(char *path, char *mode) {
    struct cache_data_entry *entry;
    struct cache_file_entry *openFile;
    struct cache_file_entry *swapCursor;
    struct cache_file_entry *cacheEntry;
    int  isReadOnly;
    int  fileSize;
    int  pageCount;

    /* disk swap request: nothing is opened */
    if (!strcmp(path, CACHE_PRE_DISK_SWAP)) {
        /* only unused files are closed (tail first) */
        while ((struct list_head *)cache_OpenFileList_6B90A0.last
                   != &cache_OpenFileList_6B90A0
               && !((struct cache_file_entry *)cache_OpenFileList_6B90A0.last)->refCount) {
            cache_CloseFile_5207F6((struct cache_file_entry *)cache_OpenFileList_6B90A0.last);
        }
        /* every file still in use is marked dirty (freed at its last close) */
        for (swapCursor = (struct cache_file_entry *)cache_OpenFileList_6B90A0.first;
             swapCursor != (struct cache_file_entry *)&cache_OpenFileList_6B90A0.last;
             swapCursor = (struct cache_file_entry *)swapCursor->node.next) {
            swapCursor->dirtyFlag = 1;
        }
        return NULL;
    }

    entry = (struct cache_data_entry *)cache_MemoryService_6B9078
        ->Alloc_55032D(24, CACHE_C, 282);
    if (!entry) {
        return NULL;
    }
    list_Insert_550ABD(&entry->node,
                                     (struct list_node *)&cache_CachedDataList_6B9088, 0);
    entry->fileHandle = 0;

    /* Read-only iff mode starts with 'r' or 'R', does not include '+'
     * as the 3rd byte, and 2nd byte is neither 't' nor 'T'
     * (so "r+" passes: only mode[2] is checked for '+'). */
    isReadOnly = (*mode == 'r' || *mode == 'R')
            && (!mode[1] || mode[2] != '+')
            && mode[1] != 't' && mode[1] != 'T';
    entry->readOnly = isReadOnly;
    entry->cacheEntry = NULL;
    entry->seekPos = 0;

    /* Case-insensitive search through OpenFileList for an existing
     * cache of this path. */
    openFile = NULL;
    for (swapCursor = (struct cache_file_entry *)cache_OpenFileList_6B90A0.first;
         swapCursor != (struct cache_file_entry *)&cache_OpenFileList_6B90A0.last;
         swapCursor = (struct cache_file_entry *)swapCursor->node.next) {
        if (!_strcmpi(path, swapCursor->path)) {
            openFile = swapCursor;
            break;
        }
    }

    if (openFile) {
        if (entry->readOnly) {
            /* move the reused file to the front of the list (most recently used) */
            if ((struct cache_file_entry *)cache_OpenFileList_6B90A0.first != openFile) {
                list_Unlink_550B29(&openFile->node);
                list_Insert_550ABD(&openFile->node,
                                                 (struct list_node *)&cache_OpenFileList_6B90A0, 0);
            }
            entry->cacheEntry = openFile;
            ++openFile->refCount;
        }
        else {
            /* write open of a file that is in use fails; an unused one is freed */
            if (openFile->refCount) {
                cache_FreeData_5207BE(entry);
                return NULL;
            }
            cache_CloseFile_5207F6(openFile);
        }
    }

    /* open the lower layer unless the cached file has a handle or all of
     * its pages are loaded */
    if ((!entry->readOnly || !entry->cacheEntry || !entry->cacheEntry->fileHandle)
        && (!entry->readOnly || !entry->cacheEntry
            || memchr(entry->cacheEntry->pageFlags, 0, (size_t)entry->cacheEntry->pageCount))) {
        entry->fileHandle = (int)cache_FilioService_6B9098->Open(path, mode);
        if (!entry->fileHandle) {
            if (entry->cacheEntry) {
                --entry->cacheEntry->refCount;
            }
            cache_FreeData_5207BE(entry);
            return NULL;
        }
        if (entry->readOnly && entry->cacheEntry) {
            /* the cached file takes over the lower-layer handle */
            entry->cacheEntry->fileHandle = entry->fileHandle;
            entry->fileHandle = 0;
        }
    }

    /* First time we see this read-only path -- measure file size and,
     * if it fits the per-file and total budget, allocate a new
     * cache_file_entry to hold the cached pages. */
    if (entry->readOnly && !entry->cacheEntry) {
        cache_FilioService_6B9098->Seek((void *)(intptr_t)entry->fileHandle, 0, 2);
        fileSize = cache_FilioService_6B9098->Tell((void *)(intptr_t)entry->fileHandle);
        cache_FilioService_6B9098->Seek((void *)(intptr_t)entry->fileHandle, 0, 0);
        pageCount = (fileSize + 2047) / 2048;
        if (fileSize < cache_MaxFileSize_634C84) {
            /* evict unused files from the tail until the new file fits */
            while (fileSize + cache_TotalCached_6B907C > cache_MaxCacheSize_634C80
                   && (struct list_head *)cache_OpenFileList_6B90A0.last
                      != &cache_OpenFileList_6B90A0
                   && !((struct cache_file_entry *)cache_OpenFileList_6B90A0.last)->refCount) {
                cache_CloseFile_5207F6((struct cache_file_entry *)cache_OpenFileList_6B90A0.last);
            }
            if (fileSize + cache_TotalCached_6B907C <= cache_MaxCacheSize_634C80) {
                /* one block: header (296) + 4 spare + page flags + file data */
                cacheEntry = (struct cache_file_entry *)cache_MemoryService_6B9078
                    ->Alloc_55032D(pageCount + fileSize + 300, CACHE_C, 404);
                if (cacheEntry) {
                    list_Insert_550ABD(&cacheEntry->node,
                                                     (struct list_node *)&cache_OpenFileList_6B90A0, 0);
                    strcpy(cacheEntry->path, path);
                    /* file data starts right after the page flags */
                    cacheEntry->dataPtr  = &cacheEntry->pageFlags[pageCount];
                    cacheEntry->fileSize = fileSize;
                    cacheEntry->pageCount = pageCount;
                    cacheEntry->refCount = 1;
                    cacheEntry->fileHandle = entry->fileHandle;
                    cacheEntry->dirtyFlag = 0;
                    memset(cacheEntry->pageFlags, 0, (size_t)pageCount);
                    cache_TotalCached_6B907C += cacheEntry->fileSize;
                    entry->cacheEntry = cacheEntry;
                    entry->fileHandle = 0;
                }
            }
        }
    }

    cache_DebugDump_5208ED();
    if (cache_DebugService_6B90B0 && (cache_DebugFlags_6B90B8 & 0x80000) != 0) {
        cache_DebugService_6B90B0->Printf_5B8A7E(OPEN_S_MODE_S_RETURN_LX, path, mode, entry);
    }
    return entry;
}

/* ------------------------------------------------------------------ */
/*  FILIO vtable -- Close / Read / Write / Tell / Seek / GetSize       */
/* ------------------------------------------------------------------ */

void __cdecl cache_Close_5202F1(struct cache_data_entry *entry) {
    struct cache_file_entry *fileCursor;

    if (entry->cacheEntry) {
        if (!--entry->cacheEntry->refCount) {
            if (entry->cacheEntry->fileHandle) {
                cache_FilioService_6B9098->Close((void *)(intptr_t)entry->cacheEntry->fileHandle);
                entry->cacheEntry->fileHandle = 0;
            }
            if (entry->cacheEntry->dirtyFlag) {
                /* dirtyFlag set: the file is not kept */
                cache_CloseFile_5207F6(entry->cacheEntry);
            }
            else {
                /* skip files still in use; the closed file is linked in front
                 * of the first unused one (unused group stays newest first,
                 * eviction takes the tail) */
                list_Unlink_550B29(&entry->cacheEntry->node);
                for (fileCursor = (struct cache_file_entry *)cache_OpenFileList_6B90A0.first;
                     fileCursor != (struct cache_file_entry *)&cache_OpenFileList_6B90A0.last
                     && fileCursor->refCount;
                     fileCursor = (struct cache_file_entry *)fileCursor->node.next) {
                    ;
                }
                list_Insert_550ABD(&entry->cacheEntry->node,
                                                 &fileCursor->node, 1);
            }
        }
    }
    else if (entry->fileHandle) {
        cache_FilioService_6B9098->Close((void *)(intptr_t)entry->fileHandle);
    }
    cache_FreeData_5207BE(entry);
    cache_DebugDump_5208ED();
    if (cache_DebugService_6B90B0 && (cache_DebugFlags_6B90B8 & 0x80000) != 0) {
        cache_DebugService_6B90B0->Printf_5B8A7E(CLOSE_LX, entry);
    }
}

size_t __cdecl cache_Read_52043F(struct cache_data_entry *entry, void *buffer, size_t size) {
    void                    *fileHandle;
    struct cache_file_entry *cacheEntry;
    int                      firstPage;
    int                      lastPage;

    fileHandle = entry->cacheEntry
               ? (void *)(intptr_t)entry->cacheEntry->fileHandle
               : (void *)(intptr_t)entry->fileHandle;
    cacheEntry = entry->cacheEntry;

    if (cacheEntry) {
        if ((int)(size + (size_t)entry->seekPos) > cacheEntry->fileSize) {
            size = (size_t)(cacheEntry->fileSize - entry->seekPos);
        }
        if ((int)size <= 0) {
            return 0;
        }
        /* pageFlags[p] != 0: the 2048-byte page is already loaded */
        firstPage = entry->seekPos >> 11;
        lastPage  = (int)((size_t)entry->seekPos + size - 1) >> 11;

        /* only the two ends are trimmed; loaded pages in the middle are read again */
        while (cacheEntry->pageFlags[firstPage] && firstPage <= lastPage) {
            ++firstPage;
        }
        while (cacheEntry->pageFlags[lastPage] && firstPage <= lastPage) {
            --lastPage;
        }

        if (firstPage <= lastPage) {
            if (!fileHandle) {
                return 0;
            }
            cache_FilioService_6B9098->Seek(fileHandle, firstPage << 11, 0);
            if (lastPage < cacheEntry->pageCount - 1) {
                if (lastPage - firstPage != -1
                    && !cache_FilioService_6B9098->Read(fileHandle,
                                                       (char *)cacheEntry->dataPtr + 2048 * firstPage,
                                                       (lastPage - firstPage + 1) << 11)) {
                    return 0;
                }
            }
            /* the last page of the file is partial */
            else if (cacheEntry->fileSize != firstPage << 11
                     && !cache_FilioService_6B9098->Read(fileHandle,
                                                         (char *)cacheEntry->dataPtr + 2048 * firstPage,
                                                         cacheEntry->fileSize - (firstPage << 11))) {
                return 0;
            }
            memset(&cacheEntry->pageFlags[firstPage], 1, (size_t)(lastPage - firstPage + 1));
        }

        memcpy(buffer, (char *)cacheEntry->dataPtr + entry->seekPos, size);
        entry->seekPos += (int)size;
        return size;
    }

    if (fileHandle) {
        return (size_t)cache_FilioService_6B9098->Read(fileHandle, buffer, (int)size);
    }
    return 0;
}

int __cdecl cache_Write_520678(struct cache_data_entry *entry, void *data, int size) {
    if (entry->fileHandle) {
        return (int)cache_FilioService_6B9098->Write((void *)(intptr_t)entry->fileHandle,
                                                     data, (unsigned int)size);
    }
    return 0;
}

int __cdecl cache_Tell_5206AD(struct cache_data_entry *entry) {
    if (entry->cacheEntry) {
        return entry->seekPos;
    }
    if (entry->fileHandle) {
        return cache_FilioService_6B9098->Tell((void *)(intptr_t)entry->fileHandle);
    }
    return 0;
}

int __cdecl cache_Seek_5206EB(struct cache_data_entry *entry, int offset, int origin) {
    struct cache_file_entry *cacheEntry = entry->cacheEntry;

    if (!cacheEntry) {
        return cache_FilioService_6B9098->Seek((void *)(intptr_t)entry->fileHandle,
                                               offset, origin);
    }
    if (origin) {
        if (origin == 1) {
            entry->seekPos += offset;
        }
        else if (origin == 2) {
            entry->seekPos = offset + cacheEntry->fileSize;
        }
        /* other origin values leave the position unchanged */
    }
    else {
        entry->seekPos = offset;
    }
    if (entry->seekPos < 0) {
        entry->seekPos = 0;
    }
    if (entry->seekPos > cacheEntry->fileSize) {
        entry->seekPos = cacheEntry->fileSize;
    }
    return entry->seekPos;
}

int __cdecl cache_Flush_52079C(struct cache_data_entry *entry) {
    int result = (int)(intptr_t)entry;
    if (!entry->cacheEntry) {
        return cache_FilioService_6B9098->GetSize((void *)(intptr_t)entry->fileHandle);
    }
    /* cached handle: no return in the original; EAX still holds the entry pointer */
    return result;
}

/* ------------------------------------------------------------------ */
/*  Internal helpers                                                    */
/* ------------------------------------------------------------------ */

void __cdecl cache_FreeData_5207BE(struct cache_data_entry *dataEntry) {
    list_Unlink_550B29(&dataEntry->node);
    if (dataEntry) {
        cache_MemoryService_6B9078->Free_550477(dataEntry, CACHE_C, 659);
    }
}

void __cdecl cache_CloseFile_5207F6(struct cache_file_entry *fileEntry) {
    struct cache_data_entry *dataEntry;

    /* detach every open handle from this file */
    for (dataEntry = (struct cache_data_entry *)cache_CachedDataList_6B9088.first;
         dataEntry != (struct cache_data_entry *)&cache_CachedDataList_6B9088.last;
         dataEntry = (struct cache_data_entry *)dataEntry->node.next) {
        if (dataEntry->cacheEntry == fileEntry) {
            dataEntry->cacheEntry = NULL;
        }
    }
    if (fileEntry->fileHandle) {
        cache_FilioService_6B9098->Close((void *)(intptr_t)fileEntry->fileHandle);
    }
    cache_TotalCached_6B907C -= fileEntry->fileSize;
    list_Unlink_550B29(&fileEntry->node);
    if (fileEntry) {
        cache_MemoryService_6B9078->Free_550477(fileEntry, CACHE_C, 692);
    }
}

/* ------------------------------------------------------------------ */
/*  Debug vtable                                                        */
/* ------------------------------------------------------------------ */

char *__cdecl cache_DebugGetInfo_52089A(int infoType) {
    switch (infoType) {
    case 0: return FILE_CACHE;
    case 1: return INSANE_FILE_CACHING_DEBUG;
    case 2: return THE_DEBUGGING_INTERFACE;
    default: return cache_EmptyString_6B90BC;
    }
}

int __cdecl cache_DebugSetFlags_5208D6(int flags) {
    cache_DebugFlags_6B90B8 = flags;
    return flags;
}

int __cdecl cache_DebugGetFlags_5208E3(void) {
    return cache_DebugFlags_6B90B8;
}

void __cdecl cache_DebugDump_5208ED(void) {
    struct cache_file_entry *fileCursor;
    int                      rowBudget;
    int                      width;

    if (!cache_DebugService_6B90B0 || (cache_DebugFlags_6B90B8 & 0xC0000000) == 0) {
        return;
    }
    rowBudget = cache_DebugService_6B90B0->GetHeight_5B8C13();
    width = cache_DebugService_6B90B0->GetWidth_5B8C20();
    cache_DebugService_6B90B0->DrawBox_5B8BE8(0, 0, width, rowBudget, ' ');
    cache_DebugService_6B90B0->SetCursor_5B89A6(0, 0);
    cache_DebugService_6B90B0->Printf_5B8A7E(CACHED_FILES);

    for (fileCursor = (struct cache_file_entry *)cache_OpenFileList_6B90A0.first;
         fileCursor != (struct cache_file_entry *)&cache_OpenFileList_6B90A0.last;
         fileCursor = (struct cache_file_entry *)fileCursor->node.next) {
        int rowSlot = rowBudget--;
        if (rowSlot < 8) {
            cache_DebugService_6B90B0->Printf_5B8A7E(ELLIPSIS);
            break;
        }
        cache_DebugService_6B90B0->Printf_5B8A7E(D_D_S,
                                        fileCursor->refCount,
                                        fileCursor->fileSize,
                                        fileCursor->path);
    }
    cache_DebugService_6B90B0->Printf_5B8A7E(TOTAL_USED_LD,      cache_TotalCached_6B907C);
    cache_DebugService_6B90B0->Printf_5B8A7E(TOTAL_AVAILABLE_LD, cache_MaxCacheSize_634C80);
    cache_DebugService_6B90B0->Printf_5B8A7E(MAXIMUM_FILE_SIZE_LD, cache_MaxFileSize_634C84);
}
