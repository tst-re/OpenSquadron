#pragma once

/**
 * @file resource.h
 * @brief GSYS Resource Manager -- async package loader with in-memory cache.
 *
 * Namespace prefix: gsys_
 *
 * One thread, the worker, loads, unloads and reads files for all others. A caller waits for the result or gets it later
 * as a message. See docs/architecture/engine/gsys.md.
 *
 * Type, length and load ask the installed sources (source.h) for a file first, then the archive.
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
 *   - 8 requests under way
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
 * The low byte is the operation. The worker does LOAD, UNLOAD and GETDATA, and two operations of the
 * manager itself. It drops a message with any other id.
 */
enum gsys_resource_msg {
    GSYS_MSG_LOAD     = 0x8000,  /**< Game -> worker: load a resource.     */
    GSYS_MSG_UNLOAD   = 0x8001,  /**< Game -> worker: unload a handle.     */
    GSYS_MSG_GETDATA  = 0x8002,  /**< Game -> worker: stream data out.     */
    GSYS_MSG_COMPLETE = 0x80FF   /**< The reply in the original. Not sent. */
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
    struct gsys_resource_entry *resource; /**< Entry from the package directory, NULL for a file of a source. */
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
 * @param cacheSize Size of the cache region in bytes, at least 32. 0 = no cache: a load that needs it fails.
 * @param flags Stored in @c gsys_ResourceManagerFlags (unused today).
 * @return 1 when the worker is running, 0 when the manager runs already or the cache or the worker could not be set up
 *         (logged). A start that failed keeps nothing and leaves a manager that runs as it is.
 * @details Assumes that the archive is open (done by @ref gsys_SetupPCResourceManager_586A00). Clears the pools,
 *          allocates @p cacheSize bytes for the cache region, and spawns the data retrieval thread.
 */
char __stdcall gsys_SetupResourceManager_586230(unsigned int cacheSize, int flags);

/**
 * @brief Full PC startup sequence -- opens @p directoryFile and @p resourceFile, loads the directory,
 *        then invokes @ref gsys_SetupResourceManager_586230.
 * @param cacheSize As in @ref gsys_SetupResourceManager_586230.
 * @param flags As in @ref gsys_SetupResourceManager_586230.
 * @param directoryFile Name of the dictionary, @c data.hdr, below the base folder of the File System.
 * @param resourceFile Name of the data file, @c data.dat.
 * @return 1 on success, 0 on any failure (logged), also when the manager runs already. A start that failed keeps
 *         nothing, so it may be tried again.
 * @details Checks that Memory / Thread / File subsystems are already initialised. Fails when the size of
 *          @p directoryFile is no multiple of its entries.
 */
char __stdcall gsys_SetupPCResourceManager_586A00(
    unsigned int cacheSize,
    int          flags,
    char        *directoryFile,
    char        *resourceFile);

/**
 * @brief Stop the worker, unregister every package, close the archive, free the dictionary and the cache region.
 * @return 1, or 0 when the manager does not run (logged).
 * @details The worker first finishes the asynchronous requests under way and sends their replies. When that takes more
 *          than 5 seconds it is terminated (logged). No other thread may use the manager meanwhile. The manager can be
 *          started again afterwards, except when the worker was terminated inside a read: the data file stays open
 *          then. The sources are removed and their files released. After a worker that was terminated their files are not
 *          released: it may have ended inside a source that then never gives up its lock.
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
 * @param resource_id Package index (0-3), or @c 0xFFFFFFFF for all packages.
 * @details Passing @c 0xFFFFFFFF unregisters every currently-registered package. The function first waits until
 *          the asynchronous requests under way are done, also those for other packages. It then frees the handles of
 *          the package, their cache blocks and its directory. A handle from a reply not yet taken is gone, too.
 * @return 1 on success. 0 when there is no such package, or when the worker cannot be asked to finish (both logged);
 *         then nothing is removed.
 */
char __stdcall gsys_UnregisterResource_586D40(unsigned int resource_id);

/* ------------------------------------------------------------------ */
/*  Lookups (synchronous, thread-safe).                               */
/* ------------------------------------------------------------------ */

/**
 * @brief Find a resource entry by slash-separated @p path. Looks in the archive only, not in the sources (source.h).
 * @param [in,out] resourceIndex @c -1 to search all packages, otherwise the package index to search. On
 *       a successful match with @c -1 it is set to the package where the entry was found.
 * @param path Slash-separated resource path.
 * @param silent Suppresses the "not found" log line when 1.
 * @details Walks one or every registered package depending on @p resourceIndex.
 */
struct gsys_resource_entry *__cdecl gsys_FindResource_586FF0(
    int *resourceIndex, const char *path, char silent);

/**
 * @brief Per-package variant of @ref gsys_FindResource_586FF0. Looks in the archive only, too.
 */
struct gsys_resource_entry *__cdecl gsys_FindResource_587060(
    unsigned int resourceIndex, const char *path, char silent);

/**
 * @brief Classify a resource: missing / file / directory.
 *
 * A file of a source is a file, whatever the archive has at its path.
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
/*  Load, unload and read.                                            */
/* ------------------------------------------------------------------ */

/*
 * One thread does the requests of all callers, in the order they were sent. A synchronous call waits for its result and
 * leaves the messages in the queue of the caller alone. Up to 8 requests can be under way. Each asynchronous one keeps
 * a place in the queue of the caller until its reply is taken, so take the replies.
 */

/**
 * @brief Request a resource load.
 * @param threadId Index of the calling gsys thread, whose queue gets the reply of an asynchronous request.
 * @param asyncStatus NULL to wait for the load. Otherwise a message that must stay valid until the reply comes.
 * @param resourceIndex Package index, or -1 to search all packages.
 * @param resourceName Slash-separated resource path.
 * @param loadFlags @ref gsys_resource_load_flags.
 * @return With @p asyncStatus NULL: the handle (0-15), or -1 on every failure (logged): no such file, a file
 *         that is damaged or compressed (see @ref gsys_GetResourceLength_587480), no free handle, cache exhausted, read
 *         error, job queue full, unknown @p threadId. A load that failed keeps no handle and no cache.
 *         Otherwise: -1 when the request was sent, 0 when it was not (no such file, job queue full, no room for the
 *         reply in the queue of the caller, unknown @p threadId); then no reply comes.
 * @details The reply to an asynchronous load is the message itself, in the queue of the caller, with the handle or -1
 *          in @c result. Its @c id is set to @c 0xFFFF when the request is sent and does not change on completion.
 *          A file that comes from a source is named in the log.
 */
int __stdcall gsys_LoadResource_586E60(int threadId, struct gsys_job_message *asyncStatus, int resourceIndex,
                                       const char *resourceName, int16_t loadFlags);

/**
 * @brief Release a previously-loaded handle (synchronous).
 * @param threadId Index of the calling gsys thread.
 * @param handleIndex Handle from @ref gsys_LoadResource_586E60.
 * @return 1 on success, 0 on failure (logged): handle not in use, job queue full, unknown @p threadId.
 */
char __stdcall gsys_UnloadResource_5872D0(int threadId, int handleIndex);

/**
 * @brief Copy data out of a previously-loaded handle.
 * @param threadId Index of the calling gsys thread, whose queue gets the reply of an asynchronous request.
 * @param asyncStatus NULL to wait for the data. Otherwise a message that must stay valid until the reply comes.
 * @param handleIndex Handle from @ref gsys_LoadResource_586E60.
 * @param offset First byte, from the start of the file.
 * @param size Number of bytes. The range must lie inside the file; 0 bytes at its end are allowed.
 * @param destBuffer Receives @p size bytes. Not valid after a failure.
 * @return With @p asyncStatus NULL: 0 on success, 1 on every failure (logged): handle not in use, range outside the
 *         file, read error, job queue full, unknown @p threadId.
 *         Otherwise: 0 when the request was sent, 1 when it was not (handle not in use, job queue full, no room for the
 *         reply in the queue of the caller, unknown @p threadId); then no reply comes.
 * @details The reply to an asynchronous request is the message itself, with 0 or 1 in @c result.
 */
char __stdcall gsys_GetData_587500(int threadId, struct gsys_job_message *asyncStatus, unsigned int handleIndex,
                                   int offset, int size, void *destBuffer);

/**
 * @brief Result of @ref gsys_LoadFile.
 */
enum gsys_load_file_result
{
    GSYS_LOAD_FILE_OK = 0,
    GSYS_LOAD_FILE_NOT_FOUND,  /**< Neither a source nor the archive has the file. */
    GSYS_LOAD_FILE_EMPTY,      /**< The file has a length of 0. */
    GSYS_LOAD_FILE_NO_MEMORY,  /**< No memory for the content. */
    GSYS_LOAD_FILE_READ_FAILED /**< The file is there and cannot be read: damaged or compressed, read error, no free
                                     handle, cache exhausted, job queue full, unknown thread. */
};

/**
 * @brief Loads a whole file into new memory.
 * @param threadId Index of the calling gsys thread.
 * @param resourceIndex Package index, or -1 to search all packages.
 * @param path Slash-separated resource path.
 * @param allocFlags @ref gsys_memory_flags for the new memory.
 * @param [out] data The content; the caller frees it with @ref gsys_free_584960. NULL on every failure.
 * @param [out] size Length of the file in bytes, 0 on every failure. May be NULL.
 * @return @ref GSYS_LOAD_FILE_OK or the reason of the failure (logged).
 * @details Not in the original, whose callers ask for the length, allocate, load, read and unload themselves. The file
 *          is looked up once, so size and content are of the same file. No package or source can be removed meanwhile. A
 *          failure keeps neither a handle nor memory. The caller decides whether the game can go on without the file.
 * @note May be called from any thread. Other calls of the resource manager wait until the file is read.
 */
enum gsys_load_file_result gsys_LoadFile(int threadId, int resourceIndex, const char *path, int allocFlags, void **data,
                                         int *size);

/**
 * @brief Gives the reason of a failure as text, for a message of the caller.
 * @param result Result of @ref gsys_LoadFile.
 * @return A constant text such as "not found".
 */
const char *gsys_GetLoadFileResultText(enum gsys_load_file_result result);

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
