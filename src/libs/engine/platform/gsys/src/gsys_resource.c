/**
 * @file gsys_resource.c
 * @brief GSYS Resource Manager -- packages, handles and the data-retrieval
 *        worker. The archive itself is read by gsys_archive.c.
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

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "gsys/resource.h"
#include "gsys/cache.h"
#include "gsys/file.h"
#include "gsys/log.h"
#include "gsys/memory.h"
#include "gsys/thread.h"
#include "internal/gsys_archive_internal.h"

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

int __stdcall gsys_GetResourceType_587390(int resourceIndex, const char *path)
{
    struct gsys_resource_entry *resource;
    int type = GSYS_RESOURCE_TYPE_MISSING;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);
    resource = gsys_FindResource_586FF0(&resourceIndex, path, 1);

    if (resource != NULL)
    {
        type = gsys_ArchiveIsDirectory(resource) ? GSYS_RESOURCE_TYPE_DIRECTORY : GSYS_RESOURCE_TYPE_FILE;
    }

    LeaveCriticalSection(&gsys_CriticalSection_6DF140);

    return type;
}

int __stdcall gsys_GetResourceLength_5873F0(int resourceIndex, const char *path)
{
    struct gsys_resource_entry *resource;
    int length;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);
    resource = gsys_FindResource_586FF0(&resourceIndex, path, 0);

    if (resource == NULL)
    {
        gsys_log_588F60("gsys_GetResourceLength(): \"%s\" not found!\n", path);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    if (gsys_ArchiveIsDirectory(resource))
    {
        gsys_log_588F60("gsys_GetResourceLength(): \"%s\" is a directory!\n", path);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    length = gsys_ArchiveGetSize(resource);

    /* Slack for the compressed form, except when the file itself asks for the cache. */
    if (gsys_ArchiveGetPackedSize(resource) != -1 && !gsys_ArchiveWantsCache(resource))
    {
        length += 64;
    }

    LeaveCriticalSection(&gsys_CriticalSection_6DF140);

    return length;
}

int __stdcall gsys_GetResourceLength_587480(int resourceIndex, const char *path)
{
    struct gsys_resource_entry *resource;
    int length;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);
    resource = gsys_FindResource_586FF0(&resourceIndex, path, 0);

    if (resource == NULL)
    {
        gsys_log_588F60("gsys_GetResourceLength(): \"%s\" not found!\n", path);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    if (gsys_ArchiveIsDirectory(resource))
    {
        gsys_log_588F60("gsys_GetResourceLength(): \"%s\" is a directory!\n", path);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    length = gsys_ArchiveGetSize(resource);
    LeaveCriticalSection(&gsys_CriticalSection_6DF140);

    return length;
}

/* ------------------------------------------------------------------ */
/*  Package registration.                                             */
/* ------------------------------------------------------------------ */

int __stdcall gsys_RegisterResource_586B90(const char *resource_name)
{
    int slotIndex;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);
    slotIndex = gsys_ArchiveRegister(resource_name);
    LeaveCriticalSection(&gsys_CriticalSection_6DF140);

    return slotIndex;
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

char __stdcall gsys_UnregisterResource_586D40(unsigned int resource_id)
{
    EnterCriticalSection(&gsys_CriticalSection_6DF140);

    if (resource_id == 0xFFFFFFFFu)
    {
        for (int slotIdx = 0; slotIdx < GSYS_RESOURCE_PACKAGE_COUNT; ++slotIdx)
        {
            if (gsys_ArchiveIsRegistered(slotIdx))
            {
                gsys_unregister_sweep_handles(slotIdx);
                gsys_ArchiveUnregister(slotIdx);
            }
        }

        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 1;
    }

    if (resource_id >= GSYS_RESOURCE_PACKAGE_COUNT)
    {
        gsys_log_588F60("gsys_UnregisterResource(): Illegal ID (%d)!\n", resource_id);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    if (!gsys_ArchiveIsRegistered((int)resource_id))
    {
        gsys_log_588F60("gsys_UnregisterResource(): Resource %d not used!\n", resource_id);
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    gsys_unregister_sweep_handles((int)resource_id);
    gsys_ArchiveUnregister((int)resource_id);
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

/* Reads a file into a cache block. Logs the reason and returns false when that fails. */
static bool gsys_resource_read_to_cache(const struct gsys_resource_handle *handle, int size, void *cacheBlock)
{
    switch (gsys_ArchiveRead(handle->resource_index, handle->resource, 0, size, cacheBlock))
    {
        case GSYS_ARCHIVE_OK:
            return true;
        case GSYS_ARCHIVE_SEEK_FAILED:
            gsys_log_588F60("gsys_LoadResource(): Error seeking in resource!\n");
            return false;
        default:
            gsys_log_588F60("gsys_LoadResource(): Error loading resource!\n");
            return false;
    }
}

static char __cdecl gsys_LoadResourceInternal_5864C0(int *outHandleIndex)
{
    int handleIdx;
    int loadSize;
    int unpackedSize;
    void *cacheBlock;
    struct gsys_job_message *message;
    struct gsys_resource_handle *handle;

    for (handleIdx = 0; handleIdx < GSYS_RESOURCE_HANDLE_COUNT; ++handleIdx)
    {
        if (gsys_ResourceHandles_6DEDF8[handleIdx].status == 0)
        {
            break;
        }
    }

    if (handleIdx == GSYS_RESOURCE_HANDLE_COUNT)
    {
        gsys_log_588F60("gsys_LoadResource(): Out of resource handles!\n");
        *outHandleIndex = -1;
        return 1;
    }

    message = gsys_DataRetrieval_6DEF78[gsys_RetrievalStructIndex_6DF164].message;
    handle = &gsys_ResourceHandles_6DEDF8[handleIdx];
    handle->status = 1;
    handle->resource = message->resource;
    handle->load_flags = (int16_t)message->data_size;
    handle->alloc = NULL;
    handle->resource_index = message->resource_index;
    handle->cache_data = NULL;
    *outHandleIndex = handleIdx;

    /* Neither the caller nor the file asks for the cache: GetData reads from the archive. */
    if ((handle->load_flags & GSYS_LOAD_PRELOAD_INTO_CACHE) == 0 && !gsys_ArchiveWantsCache(handle->resource))
    {
        return 1;
    }

    loadSize = gsys_ArchiveGetSize(handle->resource);
    unpackedSize = gsys_ArchiveGetPackedSize(handle->resource);

    /* The compressed form is read into the end of a larger block and then rejected. */
    cacheBlock = gsys_CacheAlloc_589070(unpackedSize != -1 ? loadSize + 64 : loadSize, &handle->cache_data);
    handle->cache_data = cacheBlock;

    if (cacheBlock == NULL)
    {
        gsys_log_588F60("gsys_LoadResource(): Cache exhausted!\n");
        *outHandleIndex = -1;
        return 1;
    }

    if (unpackedSize != -1)
    {
        uintptr_t readAddr = ((uintptr_t)cacheBlock + loadSize - unpackedSize + 64) & ~(uintptr_t)7;

        if (gsys_resource_read_to_cache(handle, unpackedSize, (void *)readAddr))
        {
            gsys_log_588F60("gsys_LoadResource(): Compressed resources are no longer supported!\n");
        }

        *outHandleIndex = -1;
        return 1;
    }

    if (!gsys_resource_read_to_cache(handle, loadSize, cacheBlock))
    {
        *outHandleIndex = -1;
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
static char __cdecl gsys_GetDataInternal_586750(uint8_t *outFailed)
{
    int jobIdx = gsys_RetrievalStructIndex_6DF164;
    struct gsys_job_message *message = gsys_DataRetrieval_6DEF78[jobIdx].message;
    struct gsys_resource_handle *handle;
    unsigned int bytes_per_chunk;

    *outFailed = 0;

    /* In a GETDATA request the field resource holds the handle, and resource_index the offset in the file. */
    handle = &gsys_ResourceHandles_6DEDF8[(uintptr_t)message->resource];

    if (handle->cache_data == NULL)
    {
        if (gsys_ArchiveGetPackedSize(handle->resource) != -1)
        {
            gsys_log_588F60("gsys_GetData(): Compressed resources are no longer supported!\n");
            *outFailed = 1;
            return 1;
        }

        switch (gsys_ArchiveRead(handle->resource_index, handle->resource, message->resource_index, message->data_size,
                                 message->data))
        {
            case GSYS_ARCHIVE_OK:
                break;
            case GSYS_ARCHIVE_SEEK_FAILED:
                gsys_log_588F60("gsys_GetData(): Error seeking in resource!\n");
                *outFailed = 1;
                break;
            default:
                gsys_log_588F60("gsys_GetData(): Error reading resource!\n");
                *outFailed = 1;
                break;
        }

        return 1;
    }

    /* From the cache: one chunk for each call. */
    if ((gsys_DataRetrieval_6DEF78[jobIdx].flags & GSYS_JOB_FLAG_GETDATA_INIT) == 0)
    {
        gsys_DataRetrieval_6DEF78[jobIdx].flags |= GSYS_JOB_FLAG_GETDATA_INIT;
        gsys_DataRetrieval_6DEF78[jobIdx].src = (char *)handle->cache_data + message->resource_index;
        gsys_DataRetrieval_6DEF78[jobIdx].dst = message->data;
        gsys_DataRetrieval_6DEF78[jobIdx].remaining = message->data_size;
    }

    bytes_per_chunk = (unsigned int)gsys_DataRetrieval_6DEF78[jobIdx].remaining;

    if (bytes_per_chunk >= GSYS_GETDATA_CHUNK_SIZE)
    {
        bytes_per_chunk = GSYS_GETDATA_CHUNK_SIZE;
    }

    gsys_DataRetrieval_6DEF78[jobIdx].bytes_per_chunk = (int)bytes_per_chunk;
    memcpy(gsys_DataRetrieval_6DEF78[jobIdx].dst, gsys_DataRetrieval_6DEF78[jobIdx].src, bytes_per_chunk);
    gsys_DataRetrieval_6DEF78[jobIdx].src = (char *)gsys_DataRetrieval_6DEF78[jobIdx].src + bytes_per_chunk;
    gsys_DataRetrieval_6DEF78[jobIdx].dst = (char *)gsys_DataRetrieval_6DEF78[jobIdx].dst + bytes_per_chunk;
    gsys_DataRetrieval_6DEF78[jobIdx].remaining -= (int)bytes_per_chunk;

    if (gsys_DataRetrieval_6DEF78[jobIdx].remaining == 0)
    {
        gsys_DataRetrieval_6DEF78[jobIdx].src = NULL;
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

    /* Reset the archive and the handle pool. */
    gsys_ArchiveReset();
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

char __stdcall gsys_SetupPCResourceManager_586A00(unsigned int cacheSize, int flags, char *directoryFile,
                                                  char *resourceFile)
{
    if (!gsys_GetMemoryManagerInitialized_584B10())
    {
        gsys_log_588F60("gsys_SetupPCResourceManager(): Memory has not been setup yet!\n");
        return 0;
    }

    if (!gsys_GetThreadManagerInitialized_588F50())
    {
        gsys_log_588F60("gsys_SetupPCResourceManager(): Threads have not been setup yet!\n");
        return 0;
    }

    if (!gsys_GetFileSystemInitialized_589A30())
    {
        gsys_log_588F60("gsys_SetupPCResourceManager(): File I/O has not been setup yet!\n");
        return 0;
    }

    if (!gsys_ArchiveOpen(directoryFile, resourceFile))
    {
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
