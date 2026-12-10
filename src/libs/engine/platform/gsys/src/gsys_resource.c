/**
 * @file gsys_resource.c
 * @brief GSYS Resource Manager -- package registration, path lookup and the
 *        data-retrieval worker.
 *
 * The Resource Manager is the most coupled module in GSYS: Memory, Thread,
 * File and Cache all feed into it. The public surface looks synchronous but
 * almost every call hops through a dedicated data-retrieval thread:
 *
 * @verbatim
 *   [game thread]  LoadResource / UnloadResource / GetData
 *         |
 *         v  gsys_SendMsg (0x8000 | 0x8001 | 0x8002)
 *         +-----> gsys_JobMessages_6DF170 pool
 *         |
 *   [worker]  gsys_DataRetrievalProc
 *         |   <- gsys_WaitMsg / gsys_GetMsg
 *         |
 *         |   gsys_EvalMsg
 *         |       - claims a gsys_DataRetrieval_6DEF78 slot (job slot)
 *         |       - decodes operation from the low byte of id
 *         |       - switches on operation
 *         |          0: LoadResourceInternal  (file -> cache)
 *         |          1: UnloadResourceInternal (drop handle + free cache)
 *         |          2: GetDataInternal       (cache -> caller, 4 KB chunks)
 *         |
 *         +-----> gsys_SendMsg (0x80FF reply)  [back to game thread]
 * @endverbatim
 *
 * Stack-frame hazard carried over from the original binary: the sync path
 * in LoadResource / UnloadResource / GetData originally allocated a bare
 * @c __int16 on the stack as the status cell, but the worker writes the
 * 32-bit @c result field 12 bytes past that address (offset of @c result
 * inside @c gsys_job_message). On MSVC 6.0 the unused frame padding
 * absorbed the overrun; /GS on MSVC 2022 turns it into a stack-cookie
 * crash. A full @c gsys_job_message is used on the stack instead --
 * same observable behaviour, no overrun.
 */

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "gsys/resource.h"
#include "gsys/cache.h"
#include "gsys/file.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/thread.h"
#include "internal/gsys_resource_internal.h"

/* ------------------------------------------------------------------ */
/*  On-disk package header -- 8 bytes, read by RegisterResource.      */
/* ------------------------------------------------------------------ */

#pragma pack(push, 1)
struct gsys_resource_file_header {
    int data_start;     /**< Offset of the directory, relative to the package; the directory follows the payload. */
    int directory_size; /**< Byte size of the directory; the top bit is masked off. */
};
#pragma pack(pop)

_Static_assert(sizeof(struct gsys_resource_file_header) == 8, "header must be 8 bytes");

/* ------------------------------------------------------------------ */
/*  Job-slot layout (matches the original gsys_job_slot, 56 B).       */
/* ------------------------------------------------------------------ */

struct gsys_job_slot {
    char                       operation;     /**< 0=Load, 1=Unload, 2=GetData.                     */
    char                       active;        /**< 1 while the worker owns this slot.               */
    int16_t                    status;
    struct gsys_job_message   *message;       /**< The request message from the game thread.        */
    int16_t                    flags;         /**< bit 9 (0x200): GETDATA streaming state set.      */
    int16_t                    field_A;
    void                      *src;           /**< GETDATA: current source pointer in the cache.    */
    void                      *dst;           /**< GETDATA: current destination pointer.            */
    char                       field_14[12];
    int                        bytes_per_chunk;/**< GETDATA: bytes copied in the last chunk.        */
    int                        field_24[3];
    int                        remaining;     /**< GETDATA: bytes still to copy.                    */
    int                        field_34;
};

_Static_assert(sizeof(struct gsys_job_slot) == 0x38, "gsys_job_slot must be 56 bytes");

/** GETDATA streaming-state flag (bit 9) -- set on the first streaming iteration. */
#define GSYS_JOB_FLAG_GETDATA_INIT 0x200

/** Chunk size used by GetDataInternal for cache copies. */
#define GSYS_GETDATA_CHUNK_SIZE    4096

/** Startup grace period after creating the worker thread (ms). */
#define GSYS_WORKER_BOOT_SLEEP_MS  100

/** Worker thread stack + queue budget. */
#define GSYS_WORKER_STACK_SIZE     0x2000
#define GSYS_WORKER_QUEUE_CAPACITY 8
#define GSYS_WORKER_PRIORITY       32

/* ------------------------------------------------------------------ */
/*  Module state (names and addresses preserved).                     */
/* ------------------------------------------------------------------ */

static CRITICAL_SECTION gsys_CriticalSection_6DF140;

/** Cache memory region owned by this module (handed to gsys_SetupCache). */
static struct gsys_cache *gsys_CacheMemory_6DF13C;
static unsigned int       gsys_CacheSize_6DF160;
static int                gsys_CacheSize_6DEDF0;  /* duplicate -- kept for parity. */

/** Pointer into the global directory used at lookup time. */
static struct gsys_resource_dictionary *gsys_ResourceDictionary_6DF138;
/** Global dictionary buffer allocated by SetupPCResourceManager. */
static struct gsys_resource_dictionary *gsys_MainResourceDictionary_6DF2B4;
static int                              gsys_ResourceDictionaryCount_6DF2B0;
static int                              gsys_ResourceDirectorySize_6DF3F8;

/** Main @c data.dat file handle. */
static struct gsys_data_header *gsys_MainDataFileHeader_6DF15C;

/** Pool of 4 registered packages. */
static struct gsys_resource         gsys_resources_6DF2B8[GSYS_RESOURCE_PACKAGE_COUNT];

/** Pool of 16 live resource handles. */
static struct gsys_resource_handle  gsys_ResourceHandles_6DEDF8[GSYS_RESOURCE_HANDLE_COUNT];

/** Pool of 8 job slots owned by the worker thread. */
static struct gsys_job_slot         gsys_DataRetrieval_6DEF78[GSYS_RESOURCE_JOB_COUNT];

/** Pool of 8 job messages used to send requests to the worker. */
static struct gsys_job_message      gsys_JobMessages_6DF170[GSYS_RESOURCE_JOB_MSG_COUNT];

static int  gsys_FreeJobs_6DF158;
static int  gsys_FreeJobMessagesCount_6DF168;
static int  gsys_RetrievalStructIndex_6DF164;
static int  gsys_JobIndex_6DF3F0;
static int  gsys_JobMsgIndex_6DF3F4;

static int  gsys_DataRetrievalThreadId_6DF3EC;
static int  gsys_ResourceManagerFlags_6DF3FC;

/* ------------------------------------------------------------------ */
/*  Forward declarations.                                             */
/* ------------------------------------------------------------------ */

static char __cdecl gsys_EvalMsg_5868E0(struct gsys_job_message *message);
static int          gsys_AllocJob_5869B0(void);
static int          gsys_AllocJobMsg_586FA0(void);
static char __cdecl gsys_LoadResourceInternal_5864C0(int *outHandleIndex);
static char         gsys_UnloadResourceInternal_5866D0(void);
static char __cdecl gsys_GetDataInternal_586750(uint8_t *outFailed);
static DWORD WINAPI gsys_DataRetrievalProc_586320(LPVOID threadData);

/* ------------------------------------------------------------------ */
/*  Lookups (synchronous).                                            */
/* ------------------------------------------------------------------ */

struct gsys_resource_entry *__cdecl gsys_FindResource_587060(
    unsigned int resourceIndex, const char *path, char silent) {

    struct gsys_resource_entry *directory;
    int                         entry_count;
    char                        fullPath[256];
    char                        segment[20];
    const char                 *pathCursor;
    char                       *slashPos;
    size_t                      prefixLen;

    if (resourceIndex >= GSYS_RESOURCE_PACKAGE_COUNT) {
        gsys_log_588F60("__gsys_FindResource(): Illegal resource id!\n");
        return NULL;
    }
    if (!gsys_resources_6DF2B8[resourceIndex].used) {
        gsys_log_588F60("__gsys_FindResource(): Resource %d not used!\n", resourceIndex);
        return NULL;
    }

    /* Build the effective path: package's path_prefix + "/" + caller path + "/".
     * Guard (not in the original): the copies are bounded by the buffer; a longer
     * path is cut off instead of overrunning it. */
    strncpy(fullPath, gsys_resources_6DF2B8[resourceIndex].path_prefix, sizeof(fullPath) - 1);
    fullPath[sizeof(fullPath) - 1] = '\0';
    prefixLen = strlen(fullPath);
    if (prefixLen > 0 && fullPath[prefixLen - 1] != '/') {
        if (prefixLen + 1 < sizeof(fullPath)) {
            fullPath[prefixLen++] = '/';
            fullPath[prefixLen] = '\0';
        }
    }
    strncat(fullPath, path, sizeof(fullPath) - strlen(fullPath) - 1);
    strncat(fullPath, "/", sizeof(fullPath) - strlen(fullPath) - 1);

    if (fullPath[0] == '/') {
        gsys_log_588F60("__gsys_FindResource(): Resource name may not begin with a slash!\n");
        return NULL;
    }

    directory   = gsys_resources_6DF2B8[resourceIndex].directory;
    entry_count = gsys_resources_6DF2B8[resourceIndex].entry_count;

    /* First segment. Guard (not in the original): a segment is cut to 19
     * characters so it fits the buffer; only the first 16 are compared. */
    slashPos = strchr(fullPath, '/');
    {
        ptrdiff_t segLen = slashPos - fullPath;
        if (segLen >= (ptrdiff_t)sizeof(segment)) {
            segLen = sizeof(segment) - 1;
        }
        memcpy(segment, fullPath, (size_t)segLen);
        segment[segLen] = '\0';
    }
    pathCursor = slashPos + 1;

    while (entry_count > 0) {
        int         nameMatch = strncmp(segment, directory->name, 16) == 0;
        char        flags     = directory->flags;

        if (nameMatch) {
            if (flags < 0) {
                /* Descend. Quirk: when no segment follows (the path names this
                 * directory itself), the lookup fails instead of returning it. */
                entry_count = directory->subtree_bytes >> 5;
                slashPos = strchr(pathCursor, '/');
                if (slashPos == NULL) {
                    if (!silent) {
                        gsys_log_588F60(
                            "__GSYS_FindResource(): Resource \"%s\" not found!\n",
                            fullPath);
                    }
                    return NULL;
                }
                {
                    ptrdiff_t segLen = slashPos - pathCursor;
                    if (segLen >= (ptrdiff_t)sizeof(segment)) {
                        segLen = sizeof(segment) - 1;
                    }
                    memcpy(segment, pathCursor, (size_t)segLen);
                    segment[segLen] = '\0';
                }
                pathCursor = slashPos + 1;
                ++directory;
                --entry_count;
                continue;
            }
            /* File match at this level -- return it. */
            return directory;
        }

        if (flags < 0) {
            /* Skip whole subtree. */
            int skip = directory->subtree_bytes >> 5;
            directory   += skip;
            entry_count -= skip;
        } else {
            ++directory;
            --entry_count;
        }
    }

    if (!silent) {
        gsys_log_588F60("__gsys_FindResource(): Resource \"%s\" not found!\n", fullPath);
    }
    return NULL;
}

struct gsys_resource_entry *__cdecl gsys_FindResource_586FF0(
    int *resourceIndex, const char *path, char silent) {

    unsigned int i;
    struct gsys_resource_entry *hit;

    if (*resourceIndex != -1) {
        return gsys_FindResource_587060((unsigned int)*resourceIndex, path, silent);
    }
    for (i = 0; i < GSYS_RESOURCE_PACKAGE_COUNT; ++i) {
        if (!gsys_resources_6DF2B8[i].used) {
            continue;
        }
        hit = gsys_FindResource_587060(i, path, silent);
        if (hit != NULL) {
            *resourceIndex = (int)i;
            return hit;
        }
    }
    return NULL;
}

int __stdcall gsys_GetResourceType_587390(int resourceIndex, const char *path) {
    struct gsys_resource_entry *entry;
    int                         type;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);
    entry = gsys_FindResource_586FF0(&resourceIndex, path, 1);
    type = 0;
    if (entry != NULL) {
        type = (entry->flags < 0) ? GSYS_RESOURCE_TYPE_DIRECTORY : GSYS_RESOURCE_TYPE_FILE;
    }
    LeaveCriticalSection(&gsys_CriticalSection_6DF140);
    return type;
}

int __stdcall gsys_GetResourceLength_5873F0(int resourceIndex, const char *path) {
    struct gsys_resource_entry *entry;
    int                         payload;
    int                         slack;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);
    entry = gsys_FindResource_586FF0(&resourceIndex, path, 0);
    if (entry == NULL) {
        gsys_log_588F60("gsys_GetResourceLength(): \"%s\" not found!\n", path);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }
    if (entry->flags < 0) {
        gsys_log_588F60("gsys_GetResourceLength(): \"%s\" is a directory!\n", path);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    /* 64 bytes of slack are added unless uncompressed_size is -1 or one of
     * the flag bits 0x44 (USE_UNCOMPRESSED_SIZE, ALWAYS_CACHE) is set. */
    slack = (entry->uncompressed_size == -1 || (entry->flags & 0x44) != 0) ? 0 : 64;
    payload = ((entry->flags & GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE) != 0)
                  ? entry->uncompressed_size
                  : entry->data_size;

    LeaveCriticalSection(&gsys_CriticalSection_6DF140);
    return slack + payload;
}

int __stdcall gsys_GetResourceLength_587480(int resourceIndex, const char *path) {
    struct gsys_resource_entry *entry;
    int                         payload;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);
    entry = gsys_FindResource_586FF0(&resourceIndex, path, 0);
    if (entry == NULL) {
        gsys_log_588F60("gsys_GetResourceLength(): \"%s\" not found!\n", path);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }
    if (entry->flags < 0) {
        gsys_log_588F60("gsys_GetResourceLength(): \"%s\" is a directory!\n", path);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    payload = ((entry->flags & GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE) != 0)
                  ? entry->uncompressed_size
                  : entry->data_size;
    LeaveCriticalSection(&gsys_CriticalSection_6DF140);
    return payload;
}

/* ------------------------------------------------------------------ */
/*  Package registration.                                             */
/* ------------------------------------------------------------------ */

int __stdcall gsys_RegisterResource_586B90(const char *resource_name) {
    int   dictIndex;
    int   slot;
    struct gsys_resource *res;
    int   dictDataOffset;
    struct gsys_resource_file_header fileHeader;
    unsigned int dirSize;
    void  *dirBuffer;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);

    /* Find the package by name in the global dictionary. */
    dictIndex = 0;
    while (dictIndex < gsys_ResourceDictionaryCount_6DF2B0) {
        if (strcmp(gsys_ResourceDictionary_6DF138[dictIndex].name, resource_name) == 0) {
            break;
        }
        ++dictIndex;
    }
    if (dictIndex == gsys_ResourceDictionaryCount_6DF2B0) {
        gsys_log_588F60("gsys_RegisterResource(): \"%s\" does not exist!\n", resource_name);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return -1;
    }

    /* Grab a free package slot. */
    for (slot = 0; slot < GSYS_RESOURCE_PACKAGE_COUNT; ++slot) {
        if (!gsys_resources_6DF2B8[slot].used) {
            break;
        }
    }
    if (slot == GSYS_RESOURCE_PACKAGE_COUNT) {
        gsys_log_588F60("gsys_RegisterResource(): No more free resource handles!\n");
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return -1;
    }

    dictDataOffset = gsys_ResourceDictionary_6DF138[dictIndex].data_offset;
    res = &gsys_resources_6DF2B8[slot];

    /* Seek to the package's header inside data.dat. */
    if (!gsys_SeekFile_589740(gsys_MainDataFileHeader_6DF15C, dictDataOffset, GSYS_SEEK_BEGIN)) {
        gsys_log_588F60("gsys_RegisterResource(): Error locating the resource header!\n");
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return -1;
    }

    /* Read 8-byte header (data_start + directory_size). */
    if (gsys_ReadFile_589840(&fileHeader, 1, (int)sizeof(fileHeader),
                              gsys_MainDataFileHeader_6DF15C) != sizeof(fileHeader)) {
        gsys_log_588F60("gsys_RegisterResource(): Error reading the resource header!\n");
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return -1;
    }

    /* The original masks the top bit of directory_size off before using it
     * as the directory byte count; the meaning of that bit is not known. */
    dirSize = (unsigned int)fileHeader.directory_size & 0x7FFFFFFF;
    dirBuffer = gsys_Malloc_5846F0(dirSize, GSYS_MEM_FIXED | GSYS_MEM_PERSISTENT1);
    res->directory = (struct gsys_resource_entry *)dirBuffer;
    if (dirBuffer == NULL) {
        gsys_log_588F60("gsys_RegisterResource(): No free memory!\n");
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return -1;
    }

    res->used              = 1;
    res->base_offset       = dictDataOffset;
    res->name[0] = 0;
    res->path_prefix[0]    = '\0';
    res->entry_count       = (int)(dirSize >> 5);

    if (!gsys_SeekFile_589740(gsys_MainDataFileHeader_6DF15C,
                               dictDataOffset + fileHeader.data_start,
                               GSYS_SEEK_BEGIN)) {
        gsys_log_588F60("gsys_RegisterResource(): Error locating the resource directory!\n");
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return -1;
    }
    if (gsys_ReadFile_589840(res->directory, 1, (int)dirSize,
                              gsys_MainDataFileHeader_6DF15C) != dirSize) {
        gsys_log_588F60("gsys_RegisterResource(): Error reading the resource directory!\n");
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return -1;
    }

    LeaveCriticalSection(&gsys_CriticalSection_6DF140);
    return slot;
}

/** Internal: free any cache-held handles belonging to @p packageIndex and
 *  mark them unused. Must be called with the critical section held. */
static void gsys_unregister_sweep_handles(int packageIndex) {
    int i;
    for (i = 0; i < GSYS_RESOURCE_HANDLE_COUNT; ++i) {
        struct gsys_resource_handle *h = &gsys_ResourceHandles_6DEDF8[i];
        if (h->status == 1 && h->resource_index == packageIndex) {
            if (h->cache_data != NULL) {
                gsys_CacheFree_589110(h->cache_data);
            }
            h->status = 0;
        }
    }
}

char __stdcall gsys_UnregisterResource_586D40(unsigned int resource_id) {
    EnterCriticalSection(&gsys_CriticalSection_6DF140);

    if (resource_id == 0xFFFFFFFFu) {
        int i;
        for (i = 0; i < GSYS_RESOURCE_PACKAGE_COUNT; ++i) {
            if (gsys_resources_6DF2B8[i].used == 1) {
                gsys_unregister_sweep_handles(i);
                gsys_free_584960(gsys_resources_6DF2B8[i].directory);
                gsys_resources_6DF2B8[i].used = 0;
            }
        }
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 1;
    }

    if (resource_id >= GSYS_RESOURCE_PACKAGE_COUNT) {
        gsys_log_588F60("gsys_UnregisterResource(): Illegal ID (%d)!\n", resource_id);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }
    if (!gsys_resources_6DF2B8[resource_id].used) {
        gsys_log_588F60("gsys_UnregisterResource(): Resource %d not used!\n", resource_id);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    gsys_unregister_sweep_handles((int)resource_id);
    gsys_free_584960(gsys_resources_6DF2B8[resource_id].directory);
    gsys_resources_6DF2B8[resource_id].used = 0;

    LeaveCriticalSection(&gsys_CriticalSection_6DF140);
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Job / message pools.                                              */
/* ------------------------------------------------------------------ */

static int gsys_AllocJob_5869B0(void) {
    int index;
    if (gsys_FreeJobs_6DF158 == 0) {
        gsys_log_588F60("_gsys_AllocJob(): No more free data jobs!\n");
        return -1;
    }
    index = gsys_JobIndex_6DF3F0;
    gsys_JobIndex_6DF3F0 = (gsys_JobIndex_6DF3F0 + 1) % GSYS_RESOURCE_JOB_COUNT;
    --gsys_FreeJobs_6DF158;
    return index;
}

static int gsys_AllocJobMsg_586FA0(void) {
    int index;
    if (gsys_FreeJobMessagesCount_6DF168 == 0) {
        gsys_log_588F60("_gsys_AllocJobMsg(): No more free data job messages!\n");
        return -1;
    }
    index = gsys_JobMsgIndex_6DF3F4;
    gsys_JobMsgIndex_6DF3F4 =
        (gsys_JobMsgIndex_6DF3F4 + 1) % GSYS_RESOURCE_JOB_MSG_COUNT;
    --gsys_FreeJobMessagesCount_6DF168;
    return index;
}

/* ------------------------------------------------------------------ */
/*  Worker thread: dispatcher.                                        */
/* ------------------------------------------------------------------ */

static char __cdecl gsys_EvalMsg_5868E0(struct gsys_job_message *message) {
    int slot;

    /* Accept only 0x8000..0x80FF. Signed compare in the original binary:
     * (int16_t)id >= -32512 rejects ids >= 0x8100. */
    if ((int16_t)message->id >= -32512) {
        gsys_log_588F60("EvalMsg(): Misrouted message (id: %04x)!\n", message->id);
        return 0;
    }

    slot = gsys_AllocJob_5869B0();
    if (slot == -1) {
        gsys_log_588F60("EvalMsg(): No free jobs!\n");
        return 0;
    }

    gsys_DataRetrieval_6DEF78[slot].active  = 1;
    gsys_DataRetrieval_6DEF78[slot].status  = 0;
    gsys_DataRetrieval_6DEF78[slot].message = message;

    switch ((uint8_t)message->id) {
        case 0:
            gsys_DataRetrieval_6DEF78[slot].operation = 0;
            break;
        case 1:
            gsys_DataRetrieval_6DEF78[slot].operation = 1;
            break;
        case 2:
            gsys_DataRetrieval_6DEF78[slot].operation = 2;
            gsys_DataRetrieval_6DEF78[slot].flags     = 0;
            gsys_DataRetrieval_6DEF78[slot].src       = NULL;
            break;
        default:
            gsys_log_588F60("EvalMsg(): Illegal message (id: %04x)!\n", message->id);
            break;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Worker thread: operations.                                        */
/* ------------------------------------------------------------------ */

static char __cdecl gsys_LoadResourceInternal_5864C0(int *outHandleIndex) {
    int                         slot;
    struct gsys_job_message    *message;
    struct gsys_resource_entry *entry;
    int                         uncompressed_size;
    int                         data_size;
    void                       *cache;
    int                         i;

    /* Find a free handle slot (status == 0). */
    for (i = 0; i < GSYS_RESOURCE_HANDLE_COUNT; ++i) {
        if (gsys_ResourceHandles_6DEDF8[i].status == 0) {
            break;
        }
    }
    if (i == GSYS_RESOURCE_HANDLE_COUNT) {
        gsys_log_588F60("gsys_LoadResource(): Out of resource handles!\n");
        *outHandleIndex = -1;
        return 1;
    }

    slot    = gsys_RetrievalStructIndex_6DF164;
    message = gsys_DataRetrieval_6DEF78[slot].message;

    gsys_ResourceHandles_6DEDF8[i].status         = 1;
    gsys_ResourceHandles_6DEDF8[i].resource       = message->resource;
    gsys_ResourceHandles_6DEDF8[i].load_flags     = (int16_t)message->data_size;
    gsys_ResourceHandles_6DEDF8[i].alloc          = NULL;
    gsys_ResourceHandles_6DEDF8[i].resource_index = message->resource_index;
    gsys_ResourceHandles_6DEDF8[i].cache_data     = NULL;
    *outHandleIndex = i;

    /* Metadata-only load: neither the load flag nor the entry flag asks for
     * the data to be cached -- done. */
    entry = gsys_ResourceHandles_6DEDF8[i].resource;
    if ((gsys_ResourceHandles_6DEDF8[i].load_flags & GSYS_LOAD_PRELOAD_INTO_CACHE) == 0
        && (entry->flags & GSYS_ENTRY_FLAG_ALWAYS_CACHE) == 0) {
        return 1;
    }

    uncompressed_size = ((entry->flags & GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE) != 0)
                            ? entry->uncompressed_size
                            : entry->data_size;

    /* Path A: bit 0x04 clear and uncompressed_size != -1 -- the formerly
     * compressed format. It is read and then rejected as unsupported. */
    if ((entry->flags & GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE) == 0) {
        data_size = entry->uncompressed_size;
        if (data_size != -1) {
            cache = gsys_CacheAlloc_589070(
                uncompressed_size + 64,
                &gsys_ResourceHandles_6DEDF8[i].cache_data);
            gsys_ResourceHandles_6DEDF8[i].cache_data = cache;
            if (cache == NULL) {
                gsys_log_588F60("gsys_LoadResource(): Cache exhausted!\n");
                *outHandleIndex = -1;
                return 1;
            }

            if (!gsys_SeekFile_589740(
                    gsys_MainDataFileHeader_6DF15C,
                    entry->data_offset
                        + gsys_resources_6DF2B8[message->resource_index].base_offset,
                    GSYS_SEEK_BEGIN)) {
                gsys_log_588F60("gsys_LoadResource(): Error seeking in resource!\n");
                *outHandleIndex = -1;
                return 1;
            }

            /* Temporary read buffer is 8-byte aligned inside the cache region
             * -- the 64-byte padding compensates for the rounding. */
            {
                uintptr_t base = (uintptr_t)cache + (uintptr_t)uncompressed_size
                                 - (uintptr_t)data_size + 64;
                void *readBuf = (void *)(base & ~(uintptr_t)7);
                if ((DWORD)gsys_ReadFile_589840(readBuf, 1, data_size,
                                                  gsys_MainDataFileHeader_6DF15C)
                    != (DWORD)data_size) {
                    gsys_log_588F60("gsys_LoadResource(): Error loading resource!\n");
                    *outHandleIndex = -1;
                    return 1;
                }
            }
            gsys_log_588F60(
                "gsys_LoadResource(): Compressed resources are no longer supported!\n");
            *outHandleIndex = -1;
            return 1;
        }
    }

    /* Path B: bit 0x04 set, or uncompressed_size == -1 -- plain data of the
     * selected size. */
    cache = gsys_CacheAlloc_589070(uncompressed_size,
                                    &gsys_ResourceHandles_6DEDF8[i].cache_data);
    gsys_ResourceHandles_6DEDF8[i].cache_data = cache;
    if (cache == NULL) {
        gsys_log_588F60("gsys_LoadResource(): Cache exhausted!\n");
        *outHandleIndex = -1;
        return 1;
    }
    if (!gsys_SeekFile_589740(
            gsys_MainDataFileHeader_6DF15C,
            entry->data_offset
                + gsys_resources_6DF2B8[message->resource_index].base_offset,
            GSYS_SEEK_BEGIN)) {
        gsys_log_588F60("gsys_LoadResource(): Error seeking in resource!\n");
        *outHandleIndex = -1;
        return 1;
    }
    if ((DWORD)gsys_ReadFile_589840(cache, 1, uncompressed_size,
                                     gsys_MainDataFileHeader_6DF15C)
        != (DWORD)uncompressed_size) {
        gsys_log_588F60("gsys_LoadResource(): Error loading resource!\n");
        *outHandleIndex = -1;
        return 1;
    }
    return 1;
}

static char gsys_UnloadResourceInternal_5866D0(void) {
    struct gsys_job_message *message;
    unsigned int             handleIndex;

    message     = gsys_DataRetrieval_6DEF78[gsys_RetrievalStructIndex_6DF164].message;
    handleIndex = (unsigned int)(uintptr_t)message->resource;

    if (handleIndex >= GSYS_RESOURCE_HANDLE_COUNT) {
        gsys_log_588F60("gsys_UnloadResource(): Illegal resource id %d!\n", handleIndex);
        return 1;
    }
    if (!gsys_ResourceHandles_6DEDF8[handleIndex].status) {
        gsys_log_588F60("gsys_UnloadResource(): Resource %d not used!\n", handleIndex);
        return 1;
    }
    if (gsys_ResourceHandles_6DEDF8[handleIndex].cache_data != NULL) {
        gsys_CacheFree_589110(gsys_ResourceHandles_6DEDF8[handleIndex].cache_data);
    }
    gsys_ResourceHandles_6DEDF8[handleIndex].status = 0;
    return 1;
}

/* *outFailed is a failure flag: 1 after a seek, read or unsupported-format
 * error, 0 otherwise (the original named it outDone). */
static char __cdecl gsys_GetDataInternal_586750(uint8_t *outFailed) {
    int                          slot;
    struct gsys_job_message     *message;
    struct gsys_resource_handle *handle;
    struct gsys_resource_entry  *entry;
    unsigned int                 chunk;

    *outFailed = 0;
    slot     = gsys_RetrievalStructIndex_6DF164;
    message  = gsys_DataRetrieval_6DEF78[slot].message;

    /* The message's @c resource field is actually the handle index for
     * GETDATA requests (aliased by LoadResource/GetData callers). */
    {
        unsigned int handleIndex = (unsigned int)(uintptr_t)message->resource;
        handle = &gsys_ResourceHandles_6DEDF8[handleIndex];
    }
    entry = handle->resource;

    if (handle->cache_data == NULL) {
        /* Direct file path. Bail out for the formerly compressed format
         * (uncompressed_size != -1 with bit 0x04 clear). */
        if (entry->uncompressed_size != -1
            && (entry->flags & GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE) == 0) {
            gsys_log_588F60(
                "gsys_GetData(): Compressed resources are no longer supported!\n");
            *outFailed = 1;
            return 1;
        }
        if (!gsys_SeekFile_589740(
                gsys_MainDataFileHeader_6DF15C,
                entry->data_offset + message->resource_index
                    + gsys_resources_6DF2B8[handle->resource_index].base_offset,
                GSYS_SEEK_BEGIN)) {
            gsys_log_588F60("gsys_GetData(): Error seeking in resource!\n");
            *outFailed = 1;
            return 1;
        }
        if ((DWORD)gsys_ReadFile_589840(message->data, 1, message->data_size,
                                         gsys_MainDataFileHeader_6DF15C)
            != (DWORD)message->data_size) {
            gsys_log_588F60("gsys_GetData(): Error reading resource!\n");
            *outFailed = 1;
            return 1;
        }
        return 1;
    }

    /* Cached streaming path -- 4 KB chunks. */
    if ((gsys_DataRetrieval_6DEF78[slot].flags & GSYS_JOB_FLAG_GETDATA_INIT) == 0) {
        gsys_DataRetrieval_6DEF78[slot].flags |= GSYS_JOB_FLAG_GETDATA_INIT;
        gsys_DataRetrieval_6DEF78[slot].src =
            (char *)handle->cache_data + message->resource_index;
        gsys_DataRetrieval_6DEF78[slot].dst       = message->data;
        gsys_DataRetrieval_6DEF78[slot].remaining = message->data_size;
    }

    chunk = (unsigned int)gsys_DataRetrieval_6DEF78[slot].remaining;
    if (chunk >= GSYS_GETDATA_CHUNK_SIZE) {
        chunk = GSYS_GETDATA_CHUNK_SIZE;
    }
    gsys_DataRetrieval_6DEF78[slot].bytes_per_chunk = (int)chunk;

    memcpy(gsys_DataRetrieval_6DEF78[slot].dst,
           gsys_DataRetrieval_6DEF78[slot].src,
           chunk);

    gsys_DataRetrieval_6DEF78[slot].src =
        (char *)gsys_DataRetrieval_6DEF78[slot].src + chunk;
    gsys_DataRetrieval_6DEF78[slot].dst =
        (char *)gsys_DataRetrieval_6DEF78[slot].dst + chunk;
    gsys_DataRetrieval_6DEF78[slot].remaining -= (int)chunk;

    if (gsys_DataRetrieval_6DEF78[slot].remaining == 0) {
        gsys_DataRetrieval_6DEF78[slot].src = NULL;
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Worker thread: main loop.                                         */
/* ------------------------------------------------------------------ */

static DWORD WINAPI gsys_DataRetrievalProc_586320(LPVOID threadData) {
    int selfIndex  = gsys_GetThreadSelfIndex(threadData);
    int hasPending = 0;
    int i;

    gsys_log_588F60("Data retrieval thread running.\n");

    /* Reset job-slot pool. */
    for (i = 0; i < GSYS_RESOURCE_JOB_COUNT; ++i) {
        gsys_DataRetrieval_6DEF78[i].active = 0;
    }
    gsys_JobIndex_6DF3F0                = 0;
    gsys_JobMsgIndex_6DF3F4             = 0;
    gsys_FreeJobMessagesCount_6DF168    = GSYS_RESOURCE_JOB_MSG_COUNT;
    gsys_FreeJobs_6DF158                = GSYS_RESOURCE_JOB_COUNT;
    gsys_RetrievalStructIndex_6DF164    = 0;

    for (;;) {
        struct gsys_job_slot    *jobSlot;
        struct gsys_job_message *msg;
        char                     opResult;
        int                      outHandleIndex = 0;
        uint8_t                  streamFailed     = 0;

        while (!hasPending) {
            msg = gsys_WaitMsg_588DF0(selfIndex);
            gsys_EvalMsg_5868E0(msg);
            hasPending = 1;
        }

        /* Drain any additional messages without blocking. */
        msg = gsys_GetMsg_588D30(selfIndex);
        if (msg != NULL) {
            gsys_EvalMsg_5868E0(msg);
        }

        jobSlot = &gsys_DataRetrieval_6DEF78[gsys_RetrievalStructIndex_6DF164];
        if (jobSlot->active != 1) {
            gsys_YieldThread_588B80(gsys_DataRetrievalThreadId_6DF3EC);
            continue;
        }

        /* Dispatch. */
        opResult = 0;
        switch (jobSlot->operation) {
            case 0:
                opResult = gsys_LoadResourceInternal_5864C0(&outHandleIndex);
                if (opResult == 1) {
                    jobSlot->message->status_ptr->result = outHandleIndex;
                }
                break;
            case 1:
                opResult = gsys_UnloadResourceInternal_5866D0();
                break;
            case 2:
                opResult = gsys_GetDataInternal_586750(&streamFailed);
                if (opResult == 1) {
                    if (jobSlot->src != NULL) {
                        gsys_free_584960(jobSlot->src);
                    }
                    jobSlot->message->status_ptr->result = streamFailed;
                }
                break;
            default:
                /* Illegal op -- leave opResult == 0 so we skip the reply and
                 * just release the slot on the next LABEL_23 yield. */
                break;
        }

        if (opResult == 1) {
            gsys_SendMsg_588B90(
                gsys_DataRetrievalThreadId_6DF3EC,
                jobSlot->message->thread_id,
                jobSlot->message->status_ptr,
                GSYS_SEND_MSG_FLAG_RETRY_ON_FULL);

            jobSlot->active = 0;
            gsys_RetrievalStructIndex_6DF164 =
                (gsys_RetrievalStructIndex_6DF164 + 1) % GSYS_RESOURCE_JOB_COUNT;
            ++gsys_FreeJobMessagesCount_6DF168;
            ++gsys_FreeJobs_6DF158;
        }

        if (!gsys_DataRetrieval_6DEF78[gsys_RetrievalStructIndex_6DF164].active) {
            hasPending = 0;
        }

        gsys_YieldThread_588B80(gsys_DataRetrievalThreadId_6DF3EC);
    }

    /* unreachable */
}

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                        */
/* ------------------------------------------------------------------ */

char __stdcall gsys_SetupResourceManager_586230(unsigned int cacheSize, int flags) {
    int i;
    struct gsys_cache *cacheMem;

    InitializeCriticalSection(&gsys_CriticalSection_6DF140);
    gsys_ResourceManagerFlags_6DF3FC = flags;

    /* Reset the package and handle pools. */
    for (i = 0; i < GSYS_RESOURCE_PACKAGE_COUNT; ++i) {
        gsys_resources_6DF2B8[i].used = 0;
    }
    for (i = 0; i < GSYS_RESOURCE_HANDLE_COUNT; ++i) {
        gsys_ResourceHandles_6DEDF8[i].status = 0;
    }

    gsys_CacheSize_6DF160  = cacheSize;
    gsys_CacheSize_6DEDF0  = (int)cacheSize;

    if (cacheSize != 0) {
        cacheMem = (struct gsys_cache *)gsys_Malloc_5846F0(
            cacheSize, GSYS_MEM_FIXED | GSYS_MEM_PERSISTENT2);
        gsys_CacheMemory_6DF13C = cacheMem;
        if (cacheMem == NULL) {
            gsys_log_588F60(
                "gsys_SetupResourceManager(): Could not allocate resource cache memory!\n");
            return 0;
        }
    } else {
        cacheMem = gsys_CacheMemory_6DF13C;
    }
    gsys_SetupCache_588FC0(cacheMem, gsys_CacheSize_6DEDF0);

    gsys_ResourceDictionary_6DF138      = gsys_MainResourceDictionary_6DF2B4;
    gsys_ResourceDictionaryCount_6DF2B0 =
        (int)((unsigned int)gsys_ResourceDirectorySize_6DF3F8 >> 5);

    gsys_DataRetrievalThreadId_6DF3EC = gsys_CreateThread_5887D0(
        GSYS_WORKER_QUEUE_CAPACITY,
        GSYS_WORKER_STACK_SIZE,
        GSYS_WORKER_PRIORITY,
        gsys_DataRetrievalProc_586320);
    if (gsys_DataRetrievalThreadId_6DF3EC == 0) {
        gsys_log_588F60("gsys_SetupResourceManager(): Cannot create data thread!\n");
        return 0;
    }
    {
        char started = gsys_StartThread_5889E0(gsys_DataRetrievalThreadId_6DF3EC);
        Sleep(GSYS_WORKER_BOOT_SLEEP_MS);
        return started;
    }
}

char __stdcall gsys_SetupPCResourceManager_586A00(
    unsigned int cacheSize, int flags,
    char *directoryFile, char *resourceFile) {

    struct gsys_data_header *dirFile;

    if (!gsys_GetMemoryManagerInitialized_584B10()) {
        gsys_log_588F60(
            "gsys_SetupPCResourceManager(): Memory has not been setup yet!\n");
        return 0;
    }
    if (!gsys_GetThreadManagerInitialized_588F50()) {
        gsys_log_588F60(
            "gsys_SetupPCResourceManager(): Threads have not been setup yet!\n");
        return 0;
    }
    if (!gsys_GetFileSystemInitialized_589A30()) {
        gsys_log_588F60(
            "gsys_SetupPCResourceManager(): File I/O has not been setup yet!\n");
        return 0;
    }

    dirFile = gsys_OpenFile_589280(directoryFile, "rb");
    if (dirFile == NULL) {
        gsys_log_588F60(
            "gsys_SetupPCResourceManager(): Could not open resource directory `%s'!\n",
            directoryFile);
        return 0;
    }

    gsys_ResourceDirectorySize_6DF3F8 = (int)gsys_GetFileSize_589980(dirFile);
    gsys_MainResourceDictionary_6DF2B4 = (struct gsys_resource_dictionary *)gsys_Malloc_5846F0(
        (unsigned int)gsys_ResourceDirectorySize_6DF3F8,
        GSYS_MEM_FIXED | GSYS_MEM_PERSISTENT1);
    if (gsys_MainResourceDictionary_6DF2B4 == NULL) {
        gsys_CloseFile_589680(dirFile);
        gsys_log_588F60(
            "gsys_SetupPCResourceManager(): No memory to load resource directory!\n");
        return 0;
    }

    if ((int)gsys_ReadFile_589840(gsys_MainResourceDictionary_6DF2B4, 1,
                                   gsys_ResourceDirectorySize_6DF3F8, dirFile)
        != gsys_ResourceDirectorySize_6DF3F8) {
        gsys_free_584960(gsys_MainResourceDictionary_6DF2B4);
        gsys_CloseFile_589680(dirFile);
        gsys_log_588F60(
            "gsys_SetupPCResourceManager(): Error loading resource directory `%s'!\n",
            directoryFile);
        return 0;
    }
    gsys_CloseFile_589680(dirFile);

    gsys_MainDataFileHeader_6DF15C = gsys_OpenFile_589280(resourceFile, "rb");
    if (gsys_MainDataFileHeader_6DF15C == NULL) {
        gsys_free_584960(gsys_MainResourceDictionary_6DF2B4);
        gsys_log_588F60(
            "gsys_SetupPCResourceManager(): Could not find resource file `%s'!\n",
            resourceFile);
        return 0;
    }

    return gsys_SetupResourceManager_586230(cacheSize, flags);
}

char gsys_ShutdownResourceManager_586B50(void) {
    gsys_UnregisterResource_586D40(0xFFFFFFFFu);
    gsys_ResourceManagerFlags_6DF3FC = 0;
    gsys_DeleteThread_588A70(gsys_DataRetrievalThreadId_6DF3EC);
    if (gsys_CacheMemory_6DF13C != NULL) {
        gsys_free_584960(gsys_CacheMemory_6DF13C);
        gsys_CacheMemory_6DF13C = NULL;
    }
    DeleteCriticalSection(&gsys_CriticalSection_6DF140);
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Introspection.                                                    */
/* ------------------------------------------------------------------ */

int gsys_GetResourceDictionaryCount_6DF2B0(void) {
    return gsys_ResourceDictionaryCount_6DF2B0;
}

/* ------------------------------------------------------------------ */
/*  Public async API.                                                 */
/* ------------------------------------------------------------------ */

int __stdcall gsys_LoadResource_586E60(
    int threadId, uint16_t *asyncStatus, int resourceIndex,
    const char *resourceName, int16_t loadFlags) {

    struct gsys_resource_entry *entry;
    int                         msgIndex;
    int                         result;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);

    entry = gsys_FindResource_586FF0(&resourceIndex, resourceName, 0);
    if (entry == NULL) {
        gsys_log_588F60("gsys_LoadResource(): \"%s\" (%d) not found!\n",
                         resourceName, resourceIndex);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    msgIndex = gsys_AllocJobMsg_586FA0();
    if (msgIndex == -1) {
        gsys_log_588F60("gsys_LoadResource(): Job queue is full!\n");
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    gsys_JobMessages_6DF170[msgIndex].id             = (uint16_t)GSYS_MSG_LOAD;
    gsys_JobMessages_6DF170[msgIndex].thread_id      = threadId;
    gsys_JobMessages_6DF170[msgIndex].resource       = entry;
    gsys_JobMessages_6DF170[msgIndex].resource_index = resourceIndex;
    gsys_JobMessages_6DF170[msgIndex].data_size      = loadFlags;

    if (asyncStatus != NULL) {
        *asyncStatus = (uint16_t)-1;
        gsys_JobMessages_6DF170[msgIndex].status_ptr =
            (struct gsys_job_message *)asyncStatus;
        gsys_SendMsg_588B90(threadId, gsys_DataRetrievalThreadId_6DF3EC,
                             &gsys_JobMessages_6DF170[msgIndex],
                             GSYS_SEND_MSG_FLAG_RETRY_ON_FULL);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return -1;
    }

    /* Sync path -- use a full gsys_job_message on the stack so the worker
     * has space to write @c result without trampling the stack cookie. */
    {
        struct gsys_job_message statusMsg;
        struct gsys_job_message *reply;

        memset(&statusMsg, 0, sizeof(statusMsg));
        statusMsg.id = (uint16_t)GSYS_MSG_COMPLETE;
        gsys_JobMessages_6DF170[msgIndex].status_ptr = &statusMsg;

        gsys_SendMsg_588B90(threadId, gsys_DataRetrievalThreadId_6DF3EC,
                             &gsys_JobMessages_6DF170[msgIndex],
                             GSYS_SEND_MSG_FLAG_RETRY_ON_FULL);
        for (;;) {
            reply = gsys_WaitMsg_588DF0(threadId);
            if (reply->id == (uint16_t)GSYS_MSG_COMPLETE) {
                result = reply->result;
                break;
            }
            gsys_PutbackMsg_588E50(threadId, reply);
        }
    }

    LeaveCriticalSection(&gsys_CriticalSection_6DF140);
    return result;
}

char __stdcall gsys_UnloadResource_5872D0(int threadId, int handleIndex) {
    int                      msgIndex;
    struct gsys_job_message  statusMsg;
    struct gsys_job_message *reply;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);

    msgIndex = gsys_AllocJobMsg_586FA0();
    if (msgIndex == -1) {
        gsys_log_588F60("gsys_UnloadResource(): Job queue is full!\n");
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    memset(&statusMsg, 0, sizeof(statusMsg));
    statusMsg.id = (uint16_t)GSYS_MSG_COMPLETE;

    gsys_JobMessages_6DF170[msgIndex].id         = (uint16_t)GSYS_MSG_UNLOAD;
    gsys_JobMessages_6DF170[msgIndex].thread_id  = threadId;
    gsys_JobMessages_6DF170[msgIndex].status_ptr = &statusMsg;
    gsys_JobMessages_6DF170[msgIndex].resource   =
        (struct gsys_resource_entry *)(uintptr_t)handleIndex;

    gsys_SendMsg_588B90(threadId, gsys_DataRetrievalThreadId_6DF3EC,
                         &gsys_JobMessages_6DF170[msgIndex],
                         GSYS_SEND_MSG_FLAG_RETRY_ON_FULL);
    for (;;) {
        reply = gsys_WaitMsg_588DF0(threadId);
        if (reply->id == (uint16_t)GSYS_MSG_COMPLETE) {
            break;
        }
        gsys_PutbackMsg_588E50(threadId, reply);
    }

    LeaveCriticalSection(&gsys_CriticalSection_6DF140);
    return 1;
}

char __stdcall gsys_GetData_587500(
    int threadId, struct gsys_job_message *syncStatus,
    unsigned int handleIndex, int resourceIndex,
    int size, void *destBuffer) {

    int                      msgIndex;
    struct gsys_job_message  statusMsg;
    struct gsys_job_message *reply;
    char                     result;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);

    if (handleIndex >= GSYS_RESOURCE_HANDLE_COUNT) {
        gsys_log_588F60("gsys_GetData(): Illegal resource handle (%d)!\n", handleIndex);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }
    if (!gsys_ResourceHandles_6DEDF8[handleIndex].status) {
        gsys_log_588F60("gsys_GetData(): Resource %d is not used!\n", handleIndex);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    msgIndex = gsys_AllocJobMsg_586FA0();
    if (msgIndex == -1) {
        gsys_log_588F60("gsys_GetData(): Job queue is full!\n");
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    gsys_JobMessages_6DF170[msgIndex].id             = (uint16_t)GSYS_MSG_GETDATA;
    gsys_JobMessages_6DF170[msgIndex].thread_id      = threadId;
    gsys_JobMessages_6DF170[msgIndex].resource       =
        (struct gsys_resource_entry *)(uintptr_t)handleIndex;
    gsys_JobMessages_6DF170[msgIndex].resource_index = resourceIndex;
    gsys_JobMessages_6DF170[msgIndex].data_size      = size;
    gsys_JobMessages_6DF170[msgIndex].data           = destBuffer;

    if (syncStatus != NULL) {
        syncStatus->id = (uint16_t)-1;
        gsys_JobMessages_6DF170[msgIndex].status_ptr = syncStatus;
        gsys_SendMsg_588B90(threadId, gsys_DataRetrievalThreadId_6DF3EC,
                             &gsys_JobMessages_6DF170[msgIndex],
                             GSYS_SEND_MSG_FLAG_RETRY_ON_FULL);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    memset(&statusMsg, 0, sizeof(statusMsg));
    statusMsg.id = (uint16_t)GSYS_MSG_COMPLETE;
    gsys_JobMessages_6DF170[msgIndex].status_ptr = &statusMsg;

    gsys_SendMsg_588B90(threadId, gsys_DataRetrievalThreadId_6DF3EC,
                         &gsys_JobMessages_6DF170[msgIndex],
                         GSYS_SEND_MSG_FLAG_RETRY_ON_FULL);
    for (;;) {
        reply = gsys_WaitMsg_588DF0(threadId);
        if (reply->id == (uint16_t)GSYS_MSG_COMPLETE) {
            break;
        }
        gsys_PutbackMsg_588E50(threadId, reply);
    }
    result = (char)gsys_GetJobMessageResult_588F40(reply);

    LeaveCriticalSection(&gsys_CriticalSection_6DF140);
    return result;
}
