#pragma once

/**
 * @file resource.h
 * @brief GSYS Resource Manager -- async package loader with in-memory cache.
 *
 * Namespace prefix: gsys_
 *
 * The resource manager spins up a dedicated @em data-retrieval @em thread
 * at startup that drains a per-worker message queue. Game threads enqueue
 * @c LOAD / @c UNLOAD / @c GETDATA requests; the worker completes them
 * synchronously (file -> cache copies, cache -> caller copies) and sends
 * back a @c COMPLETE message carrying an integer result.
 *
 * On-disk format:
 *   - @c data.hdr -- global directory; an array of 32-byte
 *     @ref gsys_resource_dictionary entries.
 *   - @c data.dat -- each package referenced by the global directory sits
 *     at its @c data_offset and starts with an 8-byte
 *     @c gsys_resource_file_header (data_start + directory_size). The
 *     payload blobs follow; the directory of 32-byte
 *     @ref gsys_resource_entry structures sits at @c data_start, after the
 *     payload. Both offsets are relative to the start of the package.
 *
 * Pools (pool sizes are compile-time constants):
 *   - 4 registered packages at once
 *   - 16 live resource handles
 *   - 8 in-flight async jobs
 *   - 8 pending job messages
 */

#include <stddef.h>
#include <stdint.h>

#include "gsys/thread.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Pool sizes (match the original).                                  */
/* ------------------------------------------------------------------ */
#define GSYS_RESOURCE_PACKAGE_COUNT   4   /**< gsys_resources[] size.      */
#define GSYS_RESOURCE_HANDLE_COUNT    16  /**< gsys_ResourceHandles[] size.*/
#define GSYS_RESOURCE_JOB_COUNT       8   /**< gsys_DataRetrieval[] size.  */
#define GSYS_RESOURCE_JOB_MSG_COUNT   8   /**< gsys_JobMessages[] size.    */

/** Size of each @ref gsys_resource_entry as stored on disk (4 int + flags +
 *  16-char name). The whole on-disk directory is indexed by this value. */
#define GSYS_RESOURCE_ENTRY_SIZE      32

/* ------------------------------------------------------------------ */
/*  Message ids.                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Resource Manager message ids (written to @c gsys_job_message::id).
 *
 * The worker thread accepts only ids in the @c 0x8000..0x80FF band (the
 * high byte encodes "resource-manager message"). The low byte selects
 * the operation.
 */
enum gsys_resource_msg {
    GSYS_MSG_LOAD     = 0x8000,  /**< Game -> worker: load a resource.     */
    GSYS_MSG_UNLOAD   = 0x8001,  /**< Game -> worker: unload a handle.     */
    GSYS_MSG_GETDATA  = 0x8002,  /**< Game -> worker: stream data out.     */
    GSYS_MSG_COMPLETE = 0x80FF   /**< Worker -> game: operation finished.  */
};

/**
 * @brief Load flag bits passed via @c loadFlags to @ref gsys_LoadResource_586E60.
 */
enum gsys_resource_load_flags {
    GSYS_LOAD_PRELOAD_INTO_CACHE = 0x1  /**< Read payload into the cache.  */
};

/**
 * @brief Flag bits stored in @c gsys_resource_entry::flags.
 */
enum gsys_resource_entry_flags
{
    /** Set on most file entries in the data; the reader does not test it. */
    GSYS_ENTRY_FLAG_UNKNOWN_02 = 0x02,
    /** The entry's byte size is @c uncompressed_size instead of @c data_size. */
    GSYS_ENTRY_FLAG_USE_UNCOMPRESSED_SIZE = 0x04,
    /** The entry is read into the cache by a load even without
     *  @ref GSYS_LOAD_PRELOAD_INTO_CACHE. */
    GSYS_ENTRY_FLAG_ALWAYS_CACHE = 0x40,
    /** Entry is a sub-directory (sign bit). */
    GSYS_ENTRY_FLAG_DIRECTORY = 0x80
};

/**
 * @brief Resource kind returned by @ref gsys_GetResourceType_587390.
 */
enum gsys_resource_type {
    GSYS_RESOURCE_TYPE_MISSING   = 0,
    GSYS_RESOURCE_TYPE_FILE      = 1,
    GSYS_RESOURCE_TYPE_DIRECTORY = 2
};

/* ------------------------------------------------------------------ */
/*  On-disk structures (public -- callers see entry pointers).        */
/* ------------------------------------------------------------------ */

/**
 * @brief One entry in a package directory or a sub-directory inside one.
 *
 * @c subtree_bytes is stored as a byte size (entries are 32 bytes each) so
 * that stepping past a whole sub-tree is @c entry += subtree_bytes / 32.
 */
struct gsys_resource_entry
{
    int data_offset;        /**< Byte offset of the data, relative to the package. */
    int data_size;          /**< Byte size when bit 0x04 is clear. */
    int uncompressed_size;  /**< Byte size when bit 0x04 is set; -1 if unused. Not -1 with bit 0x04
                                 clear is the compressed form, which is refused. */
    char flags;             /**< @ref gsys_resource_entry_flags. */
    char reserved_D;        /**< Never read; 0 in the data. */
    uint16_t subtree_bytes; /**< Byte size of the subtree / 32 = entries. */
    char name[16];          /**< NUL-padded entry name. */
};

/**
 * @brief One entry in the global @c data.hdr directory that names packages.
 */
struct gsys_resource_dictionary
{
    char name[16];   /**< Package name as passed to RegisterResource. */
    int reserved_10; /**< Never read; 0 in the data. */
    int reserved_14; /**< Never read; 0 in the data. */
    int reserved_18; /**< Never read; 0 in the data. */
    int data_offset; /**< Byte offset of the package inside @c data.dat. */
};
_Static_assert(sizeof(struct gsys_resource_dictionary) == 32, "gsys_resource_dictionary must be 32 bytes");

/**
 * @brief Metadata held for every loaded resource (live slot in the pool).
 */
struct gsys_resource_handle
{
    char status;                          /**< 0 = free, 1 = live. */
    char reserved_1[3];                   /**< Padding; never read or written. */
    struct gsys_resource_entry *resource; /**< Entry from the package directory. */
    struct gsys_alloc_header *alloc;      /**< Reserved for future use. */
    int16_t load_flags;                   /**< Copy of @c loadFlags. */
    char reserved_E[2];                   /**< Padding; never read or written. */
    int resource_index;                   /**< Package slot (0-3). */
    void *cache_data;                     /**< Pointer into the cache. */
};
_Static_assert(sizeof(struct gsys_resource_handle) == 24, "gsys_resource_handle must be 24 bytes");

/** Forward decl used by @ref gsys_resource_handle. */
struct gsys_alloc_header;

_Static_assert(sizeof(struct gsys_resource_entry) == GSYS_RESOURCE_ENTRY_SIZE,
               "gsys_resource_entry must remain 32 bytes.");

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Low-level resource manager initialisation.
 * @param cacheSize Cache region size. When 0 the previously allocated cache region is reused.
 * @param flags Stored in @c gsys_ResourceManagerFlags (unused today).
 * @return 1 when the worker is running, 0 on any allocation or thread-creation failure.
 * @details Assumes that the archive is open (done by @ref gsys_SetupPCResourceManager_586A00). Clears the pools,
 *          allocates @p cacheSize bytes for the cache region, and spawns the data retrieval thread.
 */
char __stdcall gsys_SetupResourceManager_586230(unsigned int cacheSize, int flags);

/**
 * @brief Full PC startup sequence -- opens @p directoryFile and @p resourceFile, loads the directory,
 *        then invokes @ref gsys_SetupResourceManager_586230.
 * @details Checks that Memory / Thread / File subsystems are already initialised. Fails when the size of
 *          @p directoryFile is no multiple of its entries.
 */
char __stdcall gsys_SetupPCResourceManager_586A00(
    unsigned int cacheSize,
    int          flags,
    char        *directoryFile,
    char        *resourceFile);

/**
 * @brief Unregister every package, stop the worker, free the cache region.
 */
char gsys_ShutdownResourceManager_586B50(void);

/* ------------------------------------------------------------------ */
/*  Package registration.                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Register a package by the name that appears in @c data.hdr.
 * @param resource_name Name of the package; case matters.
 * @return Package index (0-3) on success, -1 on any failure (log emitted).
 * @details Reads the package's directory into memory and takes a free slot. A package whose directory is outside
 *          @c data.dat or whose tree is damaged is refused and takes no slot.
 */
int __stdcall gsys_RegisterResource_586B90(const char *resource_name);

/**
 * @brief Unregister a specific package or all packages.
 * @details Passing @c 0xFFFFFFFF unregisters every currently-registered package. In either case the
 *          function walks the handle pool, frees any cache allocations belonging to the affected
 *          packages, and releases the directory memory.
 */
char __stdcall gsys_UnregisterResource_586D40(unsigned int resource_id);

/* ------------------------------------------------------------------ */
/*  Lookups (synchronous, thread-safe).                               */
/* ------------------------------------------------------------------ */

/**
 * @brief Find a resource entry by slash-separated @p path.
 * @param [in,out] resourceIndex @c -1 to search all packages, otherwise the package index to search. On
 *       a successful match with @c -1 it is set to the package where the entry was found.
 * @param path Slash-separated resource path.
 * @param silent Suppresses the "not found" log line when 1.
 * @details Walks one or every registered package depending on @p resourceIndex.
 */
struct gsys_resource_entry *__cdecl gsys_FindResource_586FF0(
    int *resourceIndex, const char *path, char silent);

/**
 * @brief Per-package variant of @ref gsys_FindResource_586FF0.
 */
struct gsys_resource_entry *__cdecl gsys_FindResource_587060(
    unsigned int resourceIndex, const char *path, char silent);

/**
 * @brief Classify a resource: missing / file / directory.
 *
 * @note Quirk: a path that names a directory is never found, because the
 *       lookup descends into a matching directory only when another path
 *       segment follows. Such a path returns @c GSYS_RESOURCE_TYPE_MISSING,
 *       so @c GSYS_RESOURCE_TYPE_DIRECTORY is never returned. The callers
 *       only test for @c GSYS_RESOURCE_TYPE_FILE.
 */
int __stdcall gsys_GetResourceType_587390(int resourceIndex, const char *path);

/**
 * @brief Buffer size needed to load a resource. The same as @ref gsys_GetResourceLength_587480.
 * @param resourceIndex Package index, or -1 to search all packages.
 * @param path Slash-separated resource path.
 * @return Size in bytes, 0 when there is no such file or it cannot be loaded.
 */
int __stdcall gsys_GetResourceLength_5873F0(int resourceIndex, const char *path);

/**
 * @brief Length of a resource in bytes.
 * @param resourceIndex Package index, or -1 to search all packages.
 * @param path Slash-separated resource path.
 * @return Length in bytes. 0 when the file is missing, is a directory, is outside @c data.dat, has a negative
 *         size or has the compressed form, which is not supported (logged).
 */
int __stdcall gsys_GetResourceLength_587480(int resourceIndex, const char *path);

/* ------------------------------------------------------------------ */
/*  Public async API.                                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Request a resource load.
 * @return Resource handle (>= 0) in sync success, @c -1 in async mode, @c 0 when there is no such file or the
 *         job queue is full, @c -1 on every other failure: no free handle, cache exhausted, read error, or a file
 *         that @ref gsys_GetResourceLength_587480 gives length 0 for. Failures are logged.
 * @details In @em async mode (@p asyncStatus non-NULL) the call posts a message to the worker thread
 *          and returns @c -1 immediately; the caller polls @c *asyncStatus for the worker's reply
 *          (filled with @c 0x80FF on completion). In @em sync mode (@p asyncStatus == NULL) the call
 *          blocks on a WaitMsg loop until the completion message arrives and returns the assigned
 *          handle index.
 */
int __stdcall gsys_LoadResource_586E60(
    int          threadId,
    uint16_t    *asyncStatus,
    int          resourceIndex,
    const char  *resourceName,
    int16_t      loadFlags);

/**
 * @brief Release a previously-loaded handle (synchronous).
 * @return 1 on success, 0 if the message queue is full (logged).
 */
char __stdcall gsys_UnloadResource_5872D0(int threadId, int handleIndex);

/**
 * @brief Copy data out of a previously-loaded handle.
 * @return Worker-supplied result (sync), or 0 in async mode / failure.
 * @details Same sync/async pattern as @ref gsys_LoadResource_586E60; passes @p size bytes from the
 *          handle's payload starting at @p resourceIndex into @p destBuffer.
 */
char __stdcall gsys_GetData_587500(
    int                      threadId,
    struct gsys_job_message *syncStatus,
    unsigned int             handleIndex,
    int                      resourceIndex,
    int                      size,
    void                    *destBuffer);

/* ------------------------------------------------------------------ */
/*  Introspection (useful for tests / diagnostics).                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Number of entries in the global package dictionary loaded from @c data.hdr.
 * @details Meaningful only after a successful SetupPC.
 */
int gsys_GetResourceDictionaryCount_6DF2B0(void);

#ifdef __cplusplus
}
#endif
