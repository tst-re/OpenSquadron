/**
 * @file gsys_resource.c
 * @brief GSYS Resource Manager: packages, handles and the data retrieval thread (the worker). The archive itself is
 *        read by gsys_archive.c, the sources that are asked before it are called by gsys_source.c.
 *
 * Load, unload and read are requests to the worker:
 *
 * @verbatim
 *   caller                         worker
 *   takes one of 8 messages
 *   sends it         ----------->  gsys_EvalMsg: takes one of 8 job slots
 *                                  does the job; a read from the cache in steps of 4 KB
 *                                  gives slot and message back
 *   takes the result <-----------  synchronous: raises an event; asynchronous: sends the message of the caller
 * @endverbatim
 *
 * The worker does the requests one after the other, in the order they were sent.
 *
 * Locks. A caller holds the lock of the manager from the lookup until the request is sent, in a synchronous call until
 * the result is there. The worker never takes it, so it can always finish. What both use is safe without it:
 * - packages, handles and cache: a caller frees them only after gsys_resource_finish_requests, or when the worker is
 *   gone. A new package takes a slot that no request uses;
 * - files of a source: the request holds the file from the lookup on, the worker gives it to the handle or back to the
 *   source. The worker does not use the list of the sources, so one can be installed at any time;
 * - the number of free messages: changed with one instruction, and lowered only under the lock.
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
#include "internal/gsys_file_internal.h"
#include "internal/gsys_source_internal.h"
#include "internal/gsys_thread_internal.h"

/* ------------------------------------------------------------------ */
/*  Jobs.                                                             */
/* ------------------------------------------------------------------ */

/** What a job does: the low byte of the id of its message. The last two are not in the original. */
enum gsys_job_operation
{
    GSYS_JOB_LOAD = 0,
    GSYS_JOB_UNLOAD = 1,
    GSYS_JOB_GETDATA = 2,
    GSYS_JOB_FLUSH = 3, /**< Nothing. Its reply tells that all requests before it are done. */
    GSYS_JOB_STOP = 4   /**< Ends the worker. */
};

/** Message id of an operation. */
#define GSYS_JOB_MSG_ID(operation) ((uint16_t)(GSYS_MSG_LOAD + (operation)))

/** A request the worker has taken. */
struct gsys_job_slot
{
    char operation;                   /**< enum gsys_job_operation. */
    char active;                      /**< 1 while the slot is in use. */
    int16_t status;                   /**< Set to 0, never read. */
    struct gsys_job_message *message; /**< The request. */
    int16_t flags;                    /**< GETDATA: GSYS_JOB_FLAG_GETDATA_INIT. */
    int16_t reserved_0A;              /**< Not used. */
    void *src;                        /**< GETDATA: next byte in the cache. */
    void *dst;                        /**< GETDATA: next byte of the caller. */
    char reserved_14[12];             /**< Not used. */
    int bytes_per_chunk;              /**< GETDATA: bytes copied in the last step. */
    int reserved_24[3];               /**< Not used. */
    int remaining;                    /**< GETDATA: bytes still to copy. */
    int reserved_34;                  /**< Not used. */
};

_Static_assert(sizeof(struct gsys_job_slot) == 0x38, "gsys_job_slot must be 56 bytes");

/** Set by the first step of a read from the cache. */
#define GSYS_JOB_FLAG_GETDATA_INIT 0x200

/** Bytes copied from the cache in one step. */
#define GSYS_GETDATA_CHUNK_SIZE 4096

/** Limit for the worker to finish its requests when the manager stops (ms). */
#define GSYS_WORKER_STOP_LIMIT_MS 5000

/** Pause between two tries to send the worker the stop message (ms). Every failed try writes a line to the log. */
#define GSYS_WORKER_STOP_RETRY_MS 250

#define GSYS_WORKER_STACK_SIZE 0x2000
#define GSYS_WORKER_PRIORITY 32

/* Port change: room for all requests and one control message, so the queue is never full. The original has 8 places. */
#define GSYS_WORKER_QUEUE_CAPACITY (GSYS_RESOURCE_JOB_MSG_COUNT + 1)

/* ------------------------------------------------------------------ */
/*  Module state.                                                     */
/* ------------------------------------------------------------------ */

/** The lock of the manager. */
static CRITICAL_SECTION gsys_CriticalSection_6DF140;

/** True between a successful start and the shutdown. */
static bool gsys_ResourceManagerRuns;

/** Memory of the cache. */
static struct gsys_cache *gsys_CacheMemory_6DF13C;

static struct gsys_resource_handle gsys_ResourceHandles_6DEDF8[GSYS_RESOURCE_HANDLE_COUNT];

/** File of a source for each handle. Empty for a free handle and for a file of the archive. */
static struct gsys_source_ref gsys_HandleSourceFiles[GSYS_RESOURCE_HANDLE_COUNT];

/** Job slots, used in turn. Only the worker uses them and the three numbers behind them while it runs. */
static struct gsys_job_slot gsys_DataRetrieval_6DEF78[GSYS_RESOURCE_JOB_COUNT];
static int gsys_FreeJobs_6DF158;
static int gsys_JobIndex_6DF3F0;             /**< Slot for the next request. */
static int gsys_RetrievalStructIndex_6DF164; /**< Slot of the job under way. */

/** Messages of the requests, used in turn. */
static struct gsys_job_message gsys_JobMessages_6DF170[GSYS_RESOURCE_JOB_MSG_COUNT];
static volatile LONG gsys_FreeJobMessagesCount_6DF168;
static int gsys_JobMsgIndex_6DF3F4; /**< Message for the next request. */

/** File of a source for each message, from the lookup until the worker does the load. */
static struct gsys_source_ref gsys_RequestSourceFiles[GSYS_RESOURCE_JOB_MSG_COUNT];

/** Request of the manager itself: flush or stop. One at a time, under the lock of the manager. */
static struct gsys_job_message gsys_ControlMessage;

/** Raised when a synchronous request is done. The lock of the manager lets one be under way at a time. */
static HANDLE gsys_RequestDoneEvent;

static int gsys_DataRetrievalThreadId_6DF3EC;
static int gsys_ResourceManagerFlags_6DF3FC;

/* ------------------------------------------------------------------ */
/*  Lookups (synchronous).                                            */
/* ------------------------------------------------------------------ */

int __stdcall gsys_GetResourceType_587390(int resourceIndex, const char *path)
{
    struct gsys_resource_entry *resource;
    struct gsys_source_ref sourceFile;
    int type = GSYS_RESOURCE_TYPE_MISSING;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);

    /* Port change: the sources are asked before the archive. */
    if (gsys_SourceFind(&resourceIndex, path, &sourceFile))
    {
        type = GSYS_RESOURCE_TYPE_FILE;
        gsys_SourceRelease(&sourceFile);
    }
    else
    {
        resource = gsys_FindResource_586FF0(&resourceIndex, path, 1);

        if (resource != NULL)
        {
            type = gsys_ArchiveIsDirectory(resource) ? GSYS_RESOURCE_TYPE_DIRECTORY : GSYS_RESOURCE_TYPE_FILE;
        }
    }

    LeaveCriticalSection(&gsys_CriticalSection_6DF140);

    return type;
}

/** Logs why the archive refuses a file. @p function is the name of the caller for the log. */
static void gsys_resource_log_refused(const char *function, const struct gsys_resource_entry *resource,
                                      enum gsys_archive_result reason)
{
    if (reason == GSYS_ARCHIVE_PACKED)
    {
        gsys_log_588F60("%s(): Resource \"%.16s\": compressed resources are no longer supported!\n", function,
                        resource->name);
    }
    else
    {
        gsys_log_588F60("%s(): Resource \"%.16s\" is damaged!\n", function, resource->name);
    }
}

/** Length of a file of the archive, 0 when it is missing or cannot be read (logged). */
static int gsys_resource_archive_length(int resourceIndex, const char *path)
{
    struct gsys_resource_entry *resource = gsys_FindResource_586FF0(&resourceIndex, path, 0);
    enum gsys_archive_result result;
    int length = 0;

    if (resource == NULL)
    {
        gsys_log_588F60("gsys_GetResourceLength(): \"%s\" not found!\n", path);
    }
    else if (gsys_ArchiveIsDirectory(resource))
    {
        gsys_log_588F60("gsys_GetResourceLength(): \"%s\" is a directory!\n", path);
    }
    else
    {
        /* Guard: a file that cannot be loaded has length 0, like a missing one. */
        result = gsys_ArchiveCheckFile(resourceIndex, resource, &length);

        if (result != GSYS_ARCHIVE_OK)
        {
            gsys_resource_log_refused("gsys_GetResourceLength", resource, result);
        }
    }

    return length;
}

int __stdcall gsys_GetResourceLength_587480(int resourceIndex, const char *path)
{
    struct gsys_source_ref sourceFile;
    int length;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);

    /* Port change: the sources are asked before the archive. */
    if (gsys_SourceFind(&resourceIndex, path, &sourceFile))
    {
        length = sourceFile.file.size;
        gsys_SourceRelease(&sourceFile);
    }
    else
    {
        length = gsys_resource_archive_length(resourceIndex, path);
    }

    LeaveCriticalSection(&gsys_CriticalSection_6DF140);

    return length;
}

/* Guard: the compressed form has length 0. The original adds 64 bytes to its size here. */
int __stdcall gsys_GetResourceLength_5873F0(int resourceIndex, const char *path)
{
    return gsys_GetResourceLength_587480(resourceIndex, path);
}

/* ------------------------------------------------------------------ */
/*  Messages.                                                         */
/* ------------------------------------------------------------------ */

/** Takes the next message. The caller holds the lock of the manager. -1 when all are in use (logged). */
static int gsys_AllocJobMsg_586FA0(void)
{
    int index;

    if (InterlockedCompareExchange(&gsys_FreeJobMessagesCount_6DF168, 0, 0) == 0)
    {
        gsys_log_588F60("_gsys_AllocJobMsg(): No more free data job messages!\n");
        return -1;
    }

    index = gsys_JobMsgIndex_6DF3F4;
    gsys_JobMsgIndex_6DF3F4 = (gsys_JobMsgIndex_6DF3F4 + 1) % GSYS_RESOURCE_JOB_MSG_COUNT;

    /* Guard: the worker raises the number at the same time. The original can lose one of the two changes. */
    InterlockedDecrement(&gsys_FreeJobMessagesCount_6DF168);

    return index;
}

/** Gives back message @p msgIdx, which gsys_AllocJobMsg_586FA0 gave last and which was not sent. */
static void gsys_resource_give_back(int msgIdx)
{
    gsys_JobMsgIndex_6DF3F4 = msgIdx;
    InterlockedIncrement(&gsys_FreeJobMessagesCount_6DF168);
}

/** Sends a filled-in request and returns at once. The worker answers with @p status. False when that fails (logged). */
static bool gsys_resource_send_async(int threadId, int msgIdx, struct gsys_job_message *status)
{
    struct gsys_job_message *request = &gsys_JobMessages_6DF170[msgIdx];
    uint16_t oldId = status->id;

    /* Guard: the reply gets its place in the queue of the caller before the request is sent, so the worker never waits
     * for room there. */
    if (!gsys_ReserveReply(threadId))
    {
        gsys_log_588F60("gsys_SendMsg(): Thread #%d does not exist or has no room for the reply!\n", threadId);
        gsys_resource_give_back(msgIdx);
        return false;
    }

    status->id = (uint16_t)-1;
    request->thread_id = threadId;
    request->status_ptr = status;

    if (!gsys_SendMsg_588B90(threadId, gsys_DataRetrievalThreadId_6DF3EC, request, 0))
    {
        /* Guard: no reply comes for a request that was not sent, so its message is free again at once. */
        gsys_CancelReply(threadId);
        gsys_resource_give_back(msgIdx);
        status->id = oldId;
        return false;
    }

    return true;
}

/**
 * Sends a request and waits until the worker has done it. False when it was not sent (logged).
 *
 * Port change: the result does not go through the queue of the caller. In the original the caller takes messages from
 * its queue and puts back those that are not the reply, without a pause, and it waits forever once the queue is full.
 */
static bool gsys_resource_send_and_wait(int threadId, struct gsys_job_message *request, int *result)
{
    struct gsys_job_message status;

    memset(&status, 0, sizeof(status));
    request->thread_id = 0;
    request->status_ptr = &status;

    if (!gsys_SendMsg_588B90(threadId, gsys_DataRetrievalThreadId_6DF3EC, request, 0))
    {
        return false;
    }

    WaitForSingleObject(gsys_RequestDoneEvent, INFINITE);
    *result = gsys_GetJobMessageResult_588F40(&status);

    return true;
}

/** Sends the synchronous request in message @p msgIdx. False when it was not sent; the message is free again then. */
static bool gsys_resource_request(int threadId, int msgIdx, int *result)
{
    if (!gsys_resource_send_and_wait(threadId, &gsys_JobMessages_6DF170[msgIdx], result))
    {
        gsys_resource_give_back(msgIdx);
        return false;
    }

    return true;
}

/**
 * Waits until the worker has done all requests. The caller holds the lock of the manager, so no new one is sent, and it
 * may change what the worker uses until it releases the lock. False when that fails (logged).
 */
static bool gsys_resource_finish_requests(void)
{
    int result;

    gsys_ControlMessage.id = GSYS_JOB_MSG_ID(GSYS_JOB_FLUSH);

    /* The worker is the sender too: the thread of the caller is not known here. */
    return gsys_resource_send_and_wait(gsys_DataRetrievalThreadId_6DF3EC, &gsys_ControlMessage, &result);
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

/** Frees a handle with its cache block and gives its file back to the source. */
static void gsys_resource_free_handle(int handleIndex)
{
    struct gsys_resource_handle *handle = &gsys_ResourceHandles_6DEDF8[handleIndex];

    gsys_CacheFree_589110(handle->cache_data);
    gsys_SourceRelease(&gsys_HandleSourceFiles[handleIndex]);
    handle->status = 0;
}

/** Frees a package with its handles and their cache blocks. The worker has no request under way. */
static void gsys_resource_unregister_package(int packageIndex)
{
    for (int i = 0; i < GSYS_RESOURCE_HANDLE_COUNT; ++i)
    {
        const struct gsys_resource_handle *handle = &gsys_ResourceHandles_6DEDF8[i];

        if (handle->status == 1 && handle->resource_index == packageIndex)
        {
            gsys_resource_free_handle(i);
        }
    }

    gsys_ArchiveUnregister(packageIndex);
}

static void gsys_resource_unregister_all(void)
{
    for (int i = 0; i < GSYS_RESOURCE_PACKAGE_COUNT; ++i)
    {
        if (gsys_ArchiveIsRegistered(i))
        {
            gsys_resource_unregister_package(i);
        }
    }
}

char __stdcall gsys_UnregisterResource_586D40(unsigned int resource_id)
{
    char result = 0;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);

    if (resource_id != 0xFFFFFFFFu && resource_id >= GSYS_RESOURCE_PACKAGE_COUNT)
    {
        gsys_log_588F60("gsys_UnregisterResource(): Illegal ID (%d)!\n", resource_id);
    }
    else if (resource_id != 0xFFFFFFFFu && !gsys_ArchiveIsRegistered((int)resource_id))
    {
        gsys_log_588F60("gsys_UnregisterResource(): Resource %d not used!\n", resource_id);
    }
    /* Guard: asynchronous requests end first. The original frees the directory while the worker still uses it. */
    else if (gsys_resource_finish_requests())
    {
        if (resource_id == 0xFFFFFFFFu)
        {
            gsys_resource_unregister_all();
        }
        else
        {
            gsys_resource_unregister_package((int)resource_id);
        }

        result = 1;
    }

    LeaveCriticalSection(&gsys_CriticalSection_6DF140);

    return result;
}

/* ------------------------------------------------------------------ */
/*  Sources. None of this is in the original.                         */
/* ------------------------------------------------------------------ */

bool gsys_AddSource(const struct gsys_source *source, int priority)
{
    bool isAdded;

    if (!gsys_ResourceManagerRuns)
    {
        gsys_log_588F60("gsys_AddSource(): The resource manager does not run!\n");
        return false;
    }

    EnterCriticalSection(&gsys_CriticalSection_6DF140);
    isAdded = gsys_SourceInsert(source, priority);
    LeaveCriticalSection(&gsys_CriticalSection_6DF140);

    return isAdded;
}

bool gsys_RemoveSource(const struct gsys_source *source)
{
    bool isRemoved = false;

    if (!gsys_ResourceManagerRuns)
    {
        gsys_log_588F60("gsys_RemoveSource(): The resource manager does not run!\n");
        return false;
    }

    EnterCriticalSection(&gsys_CriticalSection_6DF140);

    if (!gsys_SourceIsInstalled(source))
    {
        gsys_log_588F60("gsys_RemoveSource(): The source is not installed!\n");
    }
    /* The worker may be reading from the source, and requests under way hold its files. */
    else if (gsys_resource_finish_requests())
    {
        for (int i = 0; i < GSYS_RESOURCE_HANDLE_COUNT; ++i)
        {
            if (gsys_HandleSourceFiles[i].source == source)
            {
                gsys_resource_free_handle(i);
            }
        }

        gsys_SourceTakeOff(source);
        isRemoved = true;
    }

    LeaveCriticalSection(&gsys_CriticalSection_6DF140);

    return isRemoved;
}

/** Drops the files of all sources without a release. Returns their number. */
static int gsys_resource_forget_source_files(void)
{
    int count = 0;

    for (int i = 0; i < GSYS_RESOURCE_JOB_MSG_COUNT; ++i)
    {
        count += gsys_RequestSourceFiles[i].source != NULL;
    }

    for (int i = 0; i < GSYS_RESOURCE_HANDLE_COUNT; ++i)
    {
        count += gsys_HandleSourceFiles[i].source != NULL;
    }

    memset(gsys_RequestSourceFiles, 0, sizeof(gsys_RequestSourceFiles));
    memset(gsys_HandleSourceFiles, 0, sizeof(gsys_HandleSourceFiles));

    return count;
}

/* ------------------------------------------------------------------ */
/*  Worker: requests.                                                 */
/* ------------------------------------------------------------------ */

/** Takes the next job slot. -1 when all are in use (logged). */
static int gsys_AllocJob_5869B0(void)
{
    int index;

    if (gsys_FreeJobs_6DF158 == 0)
    {
        gsys_log_588F60("_gsys_AllocJob(): No more free data jobs!\n");
        return -1;
    }

    index = gsys_JobIndex_6DF3F0;
    gsys_JobIndex_6DF3F0 = (gsys_JobIndex_6DF3F0 + 1) % GSYS_RESOURCE_JOB_COUNT;
    --gsys_FreeJobs_6DF158;

    return index;
}

/** Makes a request a job. Returns 0 for a message that is no request (logged); it is dropped, without a reply. */
static char __cdecl gsys_EvalMsg_5868E0(struct gsys_job_message *message)
{
    int operation = message->id - GSYS_MSG_LOAD;
    int slot;

    if (message->id < GSYS_MSG_LOAD || message->id > GSYS_MSG_COMPLETE)
    {
        gsys_log_588F60("EvalMsg(): Misrouted message (id: %04x)!\n", message->id);
        return 0;
    }

    /* Guard: an unknown operation takes no slot. In the original its job never ends. */
    if (operation > GSYS_JOB_STOP)
    {
        gsys_log_588F60("EvalMsg(): Illegal message (id: %04x)!\n", message->id);
        return 0;
    }

    slot = gsys_AllocJob_5869B0();

    if (slot == -1)
    {
        gsys_log_588F60("EvalMsg(): No free jobs!\n");
        return 0;
    }

    gsys_DataRetrieval_6DEF78[slot].operation = (char)operation;
    gsys_DataRetrieval_6DEF78[slot].active = 1;
    gsys_DataRetrieval_6DEF78[slot].status = 0;
    gsys_DataRetrieval_6DEF78[slot].message = message;
    gsys_DataRetrieval_6DEF78[slot].flags = 0;
    gsys_DataRetrieval_6DEF78[slot].src = NULL;

    return 1;
}

/* ------------------------------------------------------------------ */
/*  Worker: operations.                                               */
/* ------------------------------------------------------------------ */

/** Reads a part of a loaded file from its source or from the archive. */
static enum gsys_archive_result gsys_resource_read_file(int handleIndex, int offset, int size, void *buffer)
{
    const struct gsys_resource_handle *handle = &gsys_ResourceHandles_6DEDF8[handleIndex];
    const struct gsys_source_ref *sourceFile = &gsys_HandleSourceFiles[handleIndex];

    if (sourceFile->source == NULL)
    {
        return gsys_ArchiveRead(handle->resource_index, handle->resource, offset, size, buffer);
    }

    return gsys_SourceRead(sourceFile, offset, size, buffer) ? GSYS_ARCHIVE_OK : GSYS_ARCHIVE_READ_FAILED;
}

/** Tells whether a file asks for the cache, whatever the caller of the load says. */
static bool gsys_resource_wants_cache(int handleIndex)
{
    const struct gsys_source_ref *sourceFile = &gsys_HandleSourceFiles[handleIndex];

    if (sourceFile->source == NULL)
    {
        return gsys_ArchiveWantsCache(gsys_ResourceHandles_6DEDF8[handleIndex].resource);
    }

    return sourceFile->file.wantsCache;
}

/** Tells the size of the file of a load, before a handle is taken. False when the archive refuses it (logged). */
static bool gsys_resource_get_load_size(const struct gsys_job_message *message,
                                        const struct gsys_source_ref *sourceFile, int *size)
{
    enum gsys_archive_result result;

    if (sourceFile->source != NULL)
    {
        *size = sourceFile->file.size;
        return true;
    }

    result = gsys_ArchiveCheckFile(message->resource_index, message->resource, size);

    if (result != GSYS_ARCHIVE_OK)
    {
        gsys_resource_log_refused("gsys_LoadResource", message->resource, result);
        return false;
    }

    return true;
}

/** Reads a file into a cache block. False when that fails (logged). */
static bool gsys_resource_read_to_cache(int handleIndex, int size, void *cacheBlock)
{
    switch (gsys_resource_read_file(handleIndex, 0, size, cacheBlock))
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
    void *cacheBlock;
    struct gsys_job_message *message = gsys_DataRetrieval_6DEF78[gsys_RetrievalStructIndex_6DF164].message;
    struct gsys_source_ref *sourceFile = &gsys_RequestSourceFiles[message - gsys_JobMessages_6DF170];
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
        gsys_SourceRelease(sourceFile);
        *outHandleIndex = -1;
        return 1;
    }

    /* Guard: a file the archive refuses takes no handle and no cache, also when it would be read later. */
    if (!gsys_resource_get_load_size(message, sourceFile, &loadSize))
    {
        *outHandleIndex = -1;
        return 1;
    }

    handle = &gsys_ResourceHandles_6DEDF8[handleIdx];
    handle->status = 1;
    handle->resource = message->resource;
    handle->load_flags = (int16_t)message->data_size;
    handle->alloc = NULL;
    handle->resource_index = message->resource_index;
    handle->cache_data = NULL;
    *outHandleIndex = handleIdx;

    /* From now on the handle holds the file of the source. */
    gsys_HandleSourceFiles[handleIdx] = *sourceFile;
    sourceFile->source = NULL;

    /* Neither the caller nor the file asks for the cache: GetData reads from the archive or the source. */
    if ((handle->load_flags & GSYS_LOAD_PRELOAD_INTO_CACHE) == 0 && !gsys_resource_wants_cache(handleIdx))
    {
        return 1;
    }

    cacheBlock = gsys_CacheAlloc_589070(loadSize, &handle->cache_data);
    handle->cache_data = cacheBlock;

    if (cacheBlock == NULL)
    {
        gsys_log_588F60("gsys_LoadResource(): Cache exhausted!\n");

        /* Guard: a load that failed gives back its handle. */
        gsys_resource_free_handle(handleIdx);
        *outHandleIndex = -1;
        return 1;
    }

    if (!gsys_resource_read_to_cache(handleIdx, loadSize, cacheBlock))
    {
        /* Guard: a load that failed gives back its handle and its cache block. */
        gsys_resource_free_handle(handleIdx);
        *outHandleIndex = -1;
    }

    return 1;
}

static char gsys_UnloadResourceInternal_5866D0(void)
{
    struct gsys_job_message *message = gsys_DataRetrieval_6DEF78[gsys_RetrievalStructIndex_6DF164].message;
    unsigned int handleIdx = (unsigned int)(uintptr_t)message->resource;

    if (handleIdx >= GSYS_RESOURCE_HANDLE_COUNT)
    {
        gsys_log_588F60("gsys_UnloadResource(): Illegal resource id %d!\n", handleIdx);
        return 1;
    }

    if (!gsys_ResourceHandles_6DEDF8[handleIdx].status)
    {
        gsys_log_588F60("gsys_UnloadResource(): Resource %d not used!\n", handleIdx);
        return 1;
    }

    gsys_resource_free_handle((int)handleIdx);

    return 1;
}

/** Logs a read outside a loaded file. */
static void gsys_resource_log_outside(int handleIndex, int offset, int size)
{
    const struct gsys_source *source = gsys_HandleSourceFiles[handleIndex].source;

    if (source != NULL)
    {
        gsys_log_588F60("gsys_GetData(): %d bytes at %d are outside a file of source \"%s\"!\n", size, offset,
                        source->name);
    }
    else
    {
        gsys_log_588F60("gsys_GetData(): %d bytes at %d are outside resource \"%.16s\"!\n", size, offset,
                        gsys_ResourceHandles_6DEDF8[handleIndex].resource->name);
    }
}

/* *outFailed is a failure flag: 1 after a seek or read error or for a range outside the file, 0 otherwise. */
static char __cdecl gsys_GetDataInternal_586750(uint8_t *outFailed)
{
    struct gsys_job_slot *job = &gsys_DataRetrieval_6DEF78[gsys_RetrievalStructIndex_6DF164];
    struct gsys_job_message *message = job->message;

    /* In a GETDATA request the field resource holds the handle, and resource_index the offset in the file. */
    int handleIndex = (int)(uintptr_t)message->resource;
    int offset = message->resource_index;
    int size = message->data_size;
    const struct gsys_resource_handle *handle = &gsys_ResourceHandles_6DEDF8[handleIndex];
    int fileSize = gsys_HandleSourceFiles[handleIndex].file.size;

    *outFailed = 0;

    if (gsys_HandleSourceFiles[handleIndex].source == NULL)
    {
        /* The load of a file of a source failed after this read was sent. */
        if (handle->resource == NULL)
        {
            gsys_log_588F60("gsys_GetData(): Resource %d is not used!\n", handleIndex);
            *outFailed = 1;
            return 1;
        }

        gsys_ArchiveCheckFile(handle->resource_index, handle->resource, &fileSize);
    }

    /* Guard: only bytes of the file are read. A read of 0 bytes at its end is one of them. */
    if (offset < 0 || size < 0 || offset > fileSize || size > fileSize - offset)
    {
        gsys_resource_log_outside(handleIndex, offset, size);
        *outFailed = 1;
        return 1;
    }

    if (handle->cache_data == NULL)
    {
        switch (gsys_resource_read_file(handleIndex, offset, size, message->data))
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
    if ((job->flags & GSYS_JOB_FLAG_GETDATA_INIT) == 0)
    {
        job->flags |= GSYS_JOB_FLAG_GETDATA_INIT;
        job->src = (char *)handle->cache_data + offset;
        job->dst = message->data;
        job->remaining = size;
    }

    job->bytes_per_chunk = job->remaining;

    if ((unsigned int)job->bytes_per_chunk > GSYS_GETDATA_CHUNK_SIZE)
    {
        job->bytes_per_chunk = GSYS_GETDATA_CHUNK_SIZE;
    }

    memcpy(job->dst, job->src, (size_t)job->bytes_per_chunk);
    job->src = (char *)job->src + job->bytes_per_chunk;
    job->dst = (char *)job->dst + job->bytes_per_chunk;
    job->remaining -= job->bytes_per_chunk;

    if (job->remaining == 0)
    {
        job->src = NULL;
        return 1;
    }

    return 0;
}

/* ------------------------------------------------------------------ */
/*  Worker: main loop.                                                */
/* ------------------------------------------------------------------ */

/** Ends the job under way: gives back its slot and its message, then tells the caller the result. */
static void gsys_resource_finish_job(int result)
{
    struct gsys_job_slot *job = &gsys_DataRetrieval_6DEF78[gsys_RetrievalStructIndex_6DF164];
    struct gsys_job_message *message = job->message;
    struct gsys_job_message *status = message->status_ptr;
    int threadId = message->thread_id;

    status->result = result;
    job->active = 0;
    gsys_RetrievalStructIndex_6DF164 = (gsys_RetrievalStructIndex_6DF164 + 1) % GSYS_RESOURCE_JOB_COUNT;
    ++gsys_FreeJobs_6DF158;

    /* Before the result: a caller that has it finds the message free. */
    if (message != &gsys_ControlMessage)
    {
        InterlockedIncrement(&gsys_FreeJobMessagesCount_6DF168);
    }

    if (threadId == 0)
    {
        SetEvent(gsys_RequestDoneEvent);
    }
    else
    {
        gsys_SendReply(gsys_DataRetrievalThreadId_6DF3EC, threadId, status);
    }
}

/** Does one step of the job under way. */
static void gsys_resource_do_job(const struct gsys_job_slot *job)
{
    int handleIndex;
    uint8_t failed;

    switch (job->operation)
    {
        case GSYS_JOB_LOAD:
            gsys_LoadResourceInternal_5864C0(&handleIndex);
            gsys_resource_finish_job(handleIndex);
            break;
        case GSYS_JOB_UNLOAD:
            gsys_UnloadResourceInternal_5866D0();
            gsys_resource_finish_job(0);
            break;
        case GSYS_JOB_GETDATA:
            if (gsys_GetDataInternal_586750(&failed) == 1)
            {
                gsys_resource_finish_job(failed);
            }

            break;
        default:
            gsys_resource_finish_job(0);
            break;
    }
}

static DWORD WINAPI gsys_DataRetrievalProc_586320(LPVOID threadData)
{
    int selfIndex = gsys_GetThreadSelfIndex(threadData);

    gsys_log_588F60("Data retrieval thread running.\n");

    for (;;)
    {
        const struct gsys_job_slot *job = &gsys_DataRetrieval_6DEF78[gsys_RetrievalStructIndex_6DF164];
        struct gsys_job_message *message = NULL;

        if (!job->active)
        {
            message = gsys_WaitMsg_588DF0(selfIndex);

            if (message == NULL)
            {
                return 0;
            }
        }
        else if (gsys_FreeJobs_6DF158 > 0)
        {
            /* Guard: a message without a free slot stays in the queue. */
            message = gsys_GetMsg_588D30(selfIndex);
        }

        if (message != NULL)
        {
            gsys_EvalMsg_5868E0(message);
        }

        /* Guard: after a message that is no request the worker waits again. The original goes on without a pause. */
        if (!job->active)
        {
            continue;
        }

        /* Port change: the worker ends itself. In the original gsys_DeleteThread_588A70 terminates it. */
        if (job->operation == GSYS_JOB_STOP)
        {
            return 0;
        }

        gsys_resource_do_job(job);
        gsys_YieldThread_588B80(selfIndex);
    }
}

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                        */
/* ------------------------------------------------------------------ */

/** Frees the cache memory. The worker is gone. */
static void gsys_resource_free_cache(void)
{
    gsys_free_584960(gsys_CacheMemory_6DF13C);
    gsys_CacheMemory_6DF13C = NULL;
}

/** Allocates the cache memory and sets the cache up. False when that fails (logged). */
static bool gsys_resource_setup_cache(unsigned int cacheSize)
{
    if (cacheSize == 0)
    {
        /* This switches the cache off. */
        gsys_SetupCache_588FC0(NULL, 0);
        return true;
    }

    gsys_CacheMemory_6DF13C = gsys_Malloc_5846F0(cacheSize, GSYS_MEM_FIXED | GSYS_MEM_PERSISTENT2);

    if (gsys_CacheMemory_6DF13C == NULL)
    {
        gsys_log_588F60("gsys_SetupResourceManager(): Could not allocate resource cache memory!\n");
        return false;
    }

    /* Guard: a cache too small for a block is an error. The manager would run without the cache asked for. */
    if (!gsys_SetupCache_588FC0(gsys_CacheMemory_6DF13C, (int)cacheSize))
    {
        gsys_log_588F60("gsys_SetupResourceManager(): A resource cache of %u bytes is too small!\n", cacheSize);
        return false;
    }

    return true;
}

/** Resets jobs and messages, then creates and starts the worker. False when that fails (logged), with nothing kept. */
static bool gsys_resource_start_worker(void)
{
    /* Port change: set before the thread runs. In the original the worker does this itself, while the caller waits for
     * 100 ms. */
    memset(gsys_DataRetrieval_6DEF78, 0, sizeof(gsys_DataRetrieval_6DEF78));
    gsys_JobIndex_6DF3F0 = 0;
    gsys_JobMsgIndex_6DF3F4 = 0;
    InterlockedExchange(&gsys_FreeJobMessagesCount_6DF168, GSYS_RESOURCE_JOB_MSG_COUNT);
    gsys_FreeJobs_6DF158 = GSYS_RESOURCE_JOB_COUNT;
    gsys_RetrievalStructIndex_6DF164 = 0;
    gsys_RequestDoneEvent = CreateEventA(NULL, FALSE, FALSE, NULL);

    if (gsys_RequestDoneEvent == NULL)
    {
        gsys_log_588F60("gsys_SetupResourceManager(): Cannot create the event for the data thread!\n");
        return false;
    }

    gsys_DataRetrievalThreadId_6DF3EC = gsys_CreateThread_5887D0(GSYS_WORKER_QUEUE_CAPACITY, GSYS_WORKER_STACK_SIZE,
                                                                 GSYS_WORKER_PRIORITY, gsys_DataRetrievalProc_586320);

    if (gsys_DataRetrievalThreadId_6DF3EC == 0)
    {
        gsys_log_588F60("gsys_SetupResourceManager(): Cannot create data thread!\n");
        CloseHandle(gsys_RequestDoneEvent);
        return false;
    }

    if (!gsys_StartThread_5889E0(gsys_DataRetrievalThreadId_6DF3EC))
    {
        /* Guard: a thread that does not start is not kept. */
        gsys_DeleteThread_588A70(gsys_DataRetrievalThreadId_6DF3EC);
        CloseHandle(gsys_RequestDoneEvent);
        return false;
    }

    return true;
}

/** Sends the worker the stop message. */
static bool gsys_resource_send_stop(void)
{
    return gsys_SendMsg_588B90(gsys_DataRetrievalThreadId_6DF3EC, gsys_DataRetrievalThreadId_6DF3EC,
                               &gsys_ControlMessage, 0) != 0;
}

/** Lets the worker finish its requests and ends it. False when it does not end in time and is terminated (logged). */
static bool gsys_resource_stop_worker(void)
{
    int remainingMs = GSYS_WORKER_STOP_LIMIT_MS;
    bool isSent;
    bool hasEnded;

    gsys_ControlMessage.id = GSYS_JOB_MSG_ID(GSYS_JOB_STOP);
    isSent = gsys_resource_send_stop();

    /* The queue has room for this message, unless other code sent its own to the worker. */
    while (!isSent && remainingMs > 0)
    {
        Sleep(GSYS_WORKER_STOP_RETRY_MS);
        remainingMs -= GSYS_WORKER_STOP_RETRY_MS;
        isSent = gsys_resource_send_stop();
    }

    hasEnded = isSent && gsys_WaitThreadEnd(gsys_DataRetrievalThreadId_6DF3EC, (DWORD)remainingMs);

    if (!hasEnded)
    {
        gsys_log_588F60("gsys_ShutdownResourceManager(): The data thread does not end and is terminated!\n");
    }

    gsys_DeleteThread_588A70(gsys_DataRetrievalThreadId_6DF3EC);

    if (!hasEnded)
    {
        /* The requests it had not done get no reply any more. */
        gsys_CancelAllReplies();
    }

    CloseHandle(gsys_RequestDoneEvent);

    return hasEnded;
}

/** True, and logged, when the manager runs already. */
static bool gsys_resource_is_running(const char *function)
{
    if (gsys_ResourceManagerRuns)
    {
        gsys_log_588F60("%s(): The resource manager runs already!\n", function);
    }

    return gsys_ResourceManagerRuns;
}

char __stdcall gsys_SetupResourceManager_586230(unsigned int cacheSize, int flags)
{
    if (gsys_resource_is_running("gsys_SetupResourceManager"))
    {
        return 0;
    }

    InitializeCriticalSection(&gsys_CriticalSection_6DF140);
    gsys_ResourceManagerFlags_6DF3FC = flags;

    /* Reset the archive, the sources and the handle pool. */
    gsys_ArchiveReset();
    gsys_SourceReset();
    gsys_resource_forget_source_files();

    for (int handleIdx = 0; handleIdx < GSYS_RESOURCE_HANDLE_COUNT; ++handleIdx)
    {
        gsys_ResourceHandles_6DEDF8[handleIdx].status = 0;
    }

    if (!gsys_resource_setup_cache(cacheSize) || !gsys_resource_start_worker())
    {
        /* Guard: a start that failed keeps nothing. */
        gsys_resource_free_cache();
        DeleteCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    gsys_ResourceManagerRuns = true;

    return 1;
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

    /* Guard: before the archive is opened. The original drops the dictionary and the data file of the manager that
     * runs. */
    if (gsys_resource_is_running("gsys_SetupPCResourceManager"))
    {
        return 0;
    }

    if (!gsys_ArchiveOpen(directoryFile, resourceFile))
    {
        return 0;
    }

    if (!gsys_SetupResourceManager_586230(cacheSize, flags))
    {
        /* Guard: a start that failed closes the archive, so that the next one can open it. */
        gsys_ArchiveClose();
        return 0;
    }

    return 1;
}

char gsys_ShutdownResourceManager_586B50(void)
{
    bool hasEnded;

    /* Guard: without a start there is nothing to stop, not even the lock. */
    if (!gsys_ResourceManagerRuns)
    {
        gsys_log_588F60("gsys_ShutdownResourceManager(): The resource manager does not run!\n");
        return 0;
    }

    EnterCriticalSection(&gsys_CriticalSection_6DF140);
    hasEnded = gsys_resource_stop_worker();

    /* A worker that was terminated inside a source has left the locks of the source taken: a release could wait
     * forever. */
    if (!hasEnded && gsys_resource_forget_source_files() > 0)
    {
        gsys_log_588F60("gsys_ShutdownResourceManager(): Files of the sources are not released!\n");
    }

    gsys_resource_unregister_all();
    gsys_SourceReset();

    /* A worker that was terminated inside the File System has left its lock taken. The data file stays open then. */
    if (hasEnded || gsys_IsFileSystemFree())
    {
        /* Guard: the original keeps the data file open and the dictionary allocated. */
        gsys_ArchiveClose();
    }

    gsys_resource_free_cache();
    gsys_ResourceManagerFlags_6DF3FC = 0;
    gsys_ResourceManagerRuns = false;
    LeaveCriticalSection(&gsys_CriticalSection_6DF140);
    DeleteCriticalSection(&gsys_CriticalSection_6DF140);

    return 1;
}

/* ------------------------------------------------------------------ */
/*  Load, unload and read.                                            */
/* ------------------------------------------------------------------ */

/** True for a handle that is in use; else logs why not. @p function is the name of the caller for the log. */
static bool gsys_resource_is_handle_used(const char *function, unsigned int handleIndex)
{
    if (handleIndex >= GSYS_RESOURCE_HANDLE_COUNT)
    {
        gsys_log_588F60("%s(): Illegal resource handle (%d)!\n", function, handleIndex);
        return false;
    }

    if (!gsys_ResourceHandles_6DEDF8[handleIndex].status)
    {
        gsys_log_588F60("%s(): Resource %d is not used!\n", function, handleIndex);
        return false;
    }

    return true;
}

/**
 * Finds the file of a load in the sources (@p sourceFile) or in the archive (@p resource). False when neither has it
 * (logged).
 */
static bool gsys_resource_find_file(int *resourceIndex, const char *resourceName, struct gsys_resource_entry **resource,
                                    struct gsys_source_ref *sourceFile)
{
    *resource = NULL;

    /* Port change: the sources are asked before the archive. */
    if (gsys_SourceFind(resourceIndex, resourceName, sourceFile))
    {
        if (sourceFile->file.origin != NULL)
        {
            gsys_log_588F60("gsys_LoadResource(): \"%s\" (%d) comes from source \"%s\", \"%s\".\n", resourceName,
                            *resourceIndex, sourceFile->source->name, sourceFile->file.origin);
        }
        else
        {
            gsys_log_588F60("gsys_LoadResource(): \"%s\" (%d) comes from source \"%s\".\n", resourceName,
                            *resourceIndex, sourceFile->source->name);
        }

        return true;
    }

    *resource = gsys_FindResource_586FF0(resourceIndex, resourceName, 0);

    if (*resource == NULL)
    {
        gsys_log_588F60("gsys_LoadResource(): \"%s\" (%d) not found!\n", resourceName, *resourceIndex);
        return false;
    }

    return true;
}

/**
 * Sends the load of a file that gsys_resource_find_file has found. The caller holds the lock of the manager. The result
 * is that of gsys_LoadResource_586E60.
 */
static int gsys_resource_load_found(int threadId, struct gsys_job_message *asyncStatus, int resourceIndex,
                                    struct gsys_resource_entry *resource, struct gsys_source_ref *sourceFile,
                                    int16_t loadFlags)
{
    struct gsys_job_message *request;
    int msgIdx;
    int result;
    bool isSent;

    /* Guard: a failure gives -1, not 0, which is the first handle. For an asynchronous load -1 says that the request
     * was sent, so 0 stays the failure there. */
    int notSent = asyncStatus != NULL ? 0 : -1;

    msgIdx = gsys_AllocJobMsg_586FA0();

    if (msgIdx == -1)
    {
        gsys_log_588F60("gsys_LoadResource(): Job queue is full!\n");
        gsys_SourceRelease(sourceFile);
        return notSent;
    }

    request = &gsys_JobMessages_6DF170[msgIdx];
    request->id = (uint16_t)GSYS_MSG_LOAD;
    request->resource = resource;
    request->resource_index = resourceIndex;
    request->data_size = loadFlags;
    gsys_RequestSourceFiles[msgIdx] = *sourceFile;

    if (asyncStatus != NULL)
    {
        isSent = gsys_resource_send_async(threadId, msgIdx, asyncStatus);
        result = -1;
    }
    else
    {
        isSent = gsys_resource_request(threadId, msgIdx, &result);
    }

    if (!isSent)
    {
        gsys_SourceRelease(&gsys_RequestSourceFiles[msgIdx]);
        result = notSent;
    }

    return result;
}

int __stdcall gsys_LoadResource_586E60(int threadId, struct gsys_job_message *asyncStatus, int resourceIndex,
                                       const char *resourceName, int16_t loadFlags)
{
    struct gsys_resource_entry *resource;
    struct gsys_source_ref sourceFile;
    int result = asyncStatus != NULL ? 0 : -1;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);

    if (gsys_resource_find_file(&resourceIndex, resourceName, &resource, &sourceFile))
    {
        result = gsys_resource_load_found(threadId, asyncStatus, resourceIndex, resource, &sourceFile, loadFlags);
    }

    LeaveCriticalSection(&gsys_CriticalSection_6DF140);

    return result;
}

char __stdcall gsys_UnloadResource_5872D0(int threadId, int handleIndex)
{
    struct gsys_job_message *request;
    int msgIdx;
    int result;
    bool isDone;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);

    /* Guard: a handle that is not in use is an error. The worker answers as if it had been unloaded. */
    if (!gsys_resource_is_handle_used("gsys_UnloadResource", (unsigned int)handleIndex))
    {
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    msgIdx = gsys_AllocJobMsg_586FA0();

    if (msgIdx == -1)
    {
        gsys_log_588F60("gsys_UnloadResource(): Job queue is full!\n");
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 0;
    }

    request = &gsys_JobMessages_6DF170[msgIdx];
    request->id = (uint16_t)GSYS_MSG_UNLOAD;
    request->resource = (struct gsys_resource_entry *)(uintptr_t)handleIndex;
    isDone = gsys_resource_request(threadId, msgIdx, &result);
    LeaveCriticalSection(&gsys_CriticalSection_6DF140);

    return isDone;
}

char __stdcall gsys_GetData_587500(int threadId, struct gsys_job_message *asyncStatus, unsigned int handleIndex,
                                   int offset, int size, void *destBuffer)
{
    struct gsys_job_message *request;
    int msgIdx;
    int result;

    EnterCriticalSection(&gsys_CriticalSection_6DF140);

    /* Guard: every failure gives 1. The original gives 0, the result of a successful read, when no request is sent. */
    if (!gsys_resource_is_handle_used("gsys_GetData", handleIndex))
    {
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 1;
    }

    msgIdx = gsys_AllocJobMsg_586FA0();

    if (msgIdx == -1)
    {
        gsys_log_588F60("gsys_GetData(): Job queue is full!\n");
        LeaveCriticalSection(&gsys_CriticalSection_6DF140);
        return 1;
    }

    request = &gsys_JobMessages_6DF170[msgIdx];
    request->id = (uint16_t)GSYS_MSG_GETDATA;
    request->resource = (struct gsys_resource_entry *)(uintptr_t)handleIndex;
    request->resource_index = offset;
    request->data_size = size;
    request->data = destBuffer;

    if (asyncStatus != NULL)
    {
        result = gsys_resource_send_async(threadId, msgIdx, asyncStatus) ? 0 : 1;
    }
    else if (!gsys_resource_request(threadId, msgIdx, &result))
    {
        result = 1;
    }

    LeaveCriticalSection(&gsys_CriticalSection_6DF140);

    return (char)result;
}

/* ------------------------------------------------------------------ */
/*  Whole files.                                                      */
/* ------------------------------------------------------------------ */

/** Size of the file of a handle in use. */
static int gsys_resource_get_handle_size(int handleIndex)
{
    const struct gsys_resource_handle *handle = &gsys_ResourceHandles_6DEDF8[handleIndex];
    int size = 0;

    if (gsys_HandleSourceFiles[handleIndex].source != NULL)
    {
        return gsys_HandleSourceFiles[handleIndex].file.size;
    }

    gsys_ArchiveCheckFile(handle->resource_index, handle->resource, &size);

    return size;
}

/** Reads the whole file of a handle into new memory. */
static enum gsys_load_file_result gsys_resource_read_all(int threadId, int handleIndex, int allocFlags, void **data,
                                                         int *size)
{
    int fileSize = gsys_resource_get_handle_size(handleIndex);
    void *buffer;

    if (fileSize == 0)
    {
        return GSYS_LOAD_FILE_EMPTY;
    }

    buffer = gsys_Malloc_5846F0((unsigned int)fileSize, allocFlags);

    if (buffer == NULL)
    {
        return GSYS_LOAD_FILE_NO_MEMORY;
    }

    if (gsys_GetData_587500(threadId, NULL, (unsigned int)handleIndex, 0, fileSize, buffer) != 0)
    {
        gsys_free_584960(buffer);
        return GSYS_LOAD_FILE_READ_FAILED;
    }

    *data = buffer;
    *size = fileSize;

    return GSYS_LOAD_FILE_OK;
}

enum gsys_load_file_result gsys_LoadFile(int threadId, int resourceIndex, const char *path, int allocFlags, void **data,
                                         int *size)
{
    enum gsys_load_file_result result = GSYS_LOAD_FILE_NOT_FOUND;
    struct gsys_resource_entry *resource;
    struct gsys_source_ref sourceFile;
    int handleIndex;
    int fileSize = 0;

    *data = NULL;

    /* Port change: one lookup and one function for a whole file; the callers of the original take the steps themselves.
     * The lock is held until the end: the handle stays valid, and nobody else gets its number. */
    EnterCriticalSection(&gsys_CriticalSection_6DF140);

    if (gsys_resource_find_file(&resourceIndex, path, &resource, &sourceFile))
    {
        result = GSYS_LOAD_FILE_READ_FAILED;
        handleIndex = gsys_resource_load_found(threadId, NULL, resourceIndex, resource, &sourceFile, 0);

        if (handleIndex != -1)
        {
            result = gsys_resource_read_all(threadId, handleIndex, allocFlags, data, &fileSize);
            gsys_UnloadResource_5872D0(threadId, handleIndex);
        }
    }

    LeaveCriticalSection(&gsys_CriticalSection_6DF140);

    if (result != GSYS_LOAD_FILE_OK)
    {
        gsys_log_588F60("gsys_LoadFile(): \"%s\": %s!\n", path, gsys_GetLoadFileResultText(result));
    }

    if (size != NULL)
    {
        *size = fileSize;
    }

    return result;
}

const char *gsys_GetLoadFileResultText(enum gsys_load_file_result result)
{
    switch (result)
    {
        case GSYS_LOAD_FILE_OK:
            return "loaded";
        case GSYS_LOAD_FILE_NOT_FOUND:
            return "not found";
        case GSYS_LOAD_FILE_EMPTY:
            return "empty";
        case GSYS_LOAD_FILE_NO_MEMORY:
            return "no memory";
        default:
            return "cannot be read";
    }
}
