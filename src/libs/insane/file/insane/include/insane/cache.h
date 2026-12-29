#pragma once

/**
 * @file cache.h
 * @brief Cache layer of FILIO: keeps files opened for reading in memory.
 *
 * A file opened for reading in binary mode is kept in pages of 2048 bytes, which are loaded when they are read. After
 * its last close it stays in memory until another file needs the space. Every other open goes to the next layer, and so
 * does a file that is too large, has a path of CACHE_PATH_SIZE characters or more, has no known length, or is opened
 * while a file is open for writing.
 *
 * Services it uses: @c FILIO.chainto (the next layer), @c MEMORY.buffers and, if there is one, @c VIRTHERC.debug.
 * Services it registers: @c LECMODULE=insane_cache, @c DEBUG=insane_cache and @c FILIO=insane_cache.
 */

#include <stddef.h>

#include "lecshare/types.h"
#include "insane/filio.h"
#include "insane/memory.h"
#include "list/list.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** Length of a page in bytes. */
#define CACHE_PAGE_SIZE 2048

/** Space for the path of a file in memory, with its end. */
#define CACHE_PATH_SIZE 264

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

struct virtherc_vtable;

/** A file in memory, shared by all its handles. One block: this header, the page flags and the content. */
struct cache_file_entry
{
    struct list_node node;      /**< +0x00, node of cache_FileList_6B90A0 */
    char path[CACHE_PATH_SIZE]; /**< +0x08, path it was opened with first */
    int fileSize;               /**< +0x110, length in bytes */
    int pageCount;              /**< +0x114, number of pages */
    unsigned char *dataPtr;     /**< +0x118, content, behind the page flags */
    void *fileHandle;           /**< +0x11C, handle of the next layer, or NULL */
    int refCount;               /**< +0x120, open handles */
    int dirtyFlag;              /**< +0x124, not 0: the file goes at its last close */
    unsigned char pageFlags[1]; /**< +0x128, pageCount flags; not 0: the page is loaded */
};

/** An open file: either a file in memory (cacheEntry) or a handle of the next layer (fileHandle). */
struct cache_handle
{
    struct list_node node;               /**< +0x00, node of cache_HandleList_6B9088 */
    int readOnly;                        /**< +0x08, not 0: opened for reading only */
    struct cache_file_entry *cacheEntry; /**< +0x0C, file in memory, or NULL */
    int seekPos;                         /**< +0x10, position in the file in memory */
    void *fileHandle;                    /**< +0x14, handle of the next layer, or NULL */
};

/** Table of the service @c DEBUG=insane_cache. */
struct cache_debug_vtable
{
    char *(__cdecl *GetInfo_52089A)(int infoType);
    int(__cdecl *SetFlags_5208D6)(int flags);
    int(__cdecl *GetFlags_5208E3)(void);
};

/* ------------------------------------------------------------------ */
/*  Module                                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Registers the services of the cache.
 * @param share Service table.
 * @param param Configuration of the module, passed to every service lookup.
 * @return 0.
 */
int __cdecl cache_InitCacheModule_51FBE0(struct lec_share *share, void *param);

/**
 * @brief Sets the limits from pairs of a key and a value that end with the key 0. The game does not call it.
 * @param key First key: 1 = bytes the cache may hold in all, 2 = size from which on a file is not kept.
 * @return 0, or -1 for an unknown key; the pairs before it count.
 */
int __cdecl cache_Configure_51FC36(int key, ...);

/**
 * @brief Unregisters the services.
 * @return Result of the last call to the service table. No caller uses it.
 */
int __cdecl cache_Shutdown_51FCB0(void);

/**
 * @brief Looks up the services the cache uses and empties its lists.
 * @return 0, or -1 without the next layer or the memory service.
 */
int __cdecl cache_Startup_51FCE7(void);

/**
 * @brief Drops all files, closes and frees the handles that are still open, and releases the services.
 * @return Result of the last call to the service table. No caller uses it.
 */
int __cdecl cache_Cleanup_51FDA4(void);

/* ------------------------------------------------------------------ */
/*  Functions of the layer                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Opens a file.
 * @param path Path of the file. The cache compares paths without case. The command @c $CACHE_PRE_DISK_SWAP$ opens
 *        nothing: it drops the unused files and marks the others to go at their last close.
 * @param mode Mode of fopen.
 * @return The handle, or NULL: the next layer cannot open the file, memory is missing, the path is the command, or
 *         the file is in use through the cache and @p mode is not one that the cache serves.
 */
void *__cdecl cache_Open_51FE07(const char *path, const char *mode);

/**
 * @brief Closes a handle. A file in memory stays there after its last close, without a handle of the next layer.
 * @param handle The handle.
 */
void __cdecl cache_Close_5202F1(void *handle);

/**
 * @brief Reads from the position on, and loads the pages that are missing. The position moves by the bytes read.
 * @param handle The handle.
 * @param buffer Receives the data.
 * @param size Bytes to read.
 * @return Bytes read. Less than @p size at the end of the file and when the next layer gives less; the next read tries
 *         to load the missing pages again.
 */
int __cdecl cache_Read_52043F(void *handle, void *buffer, int size);

/**
 * @brief Writes through the next layer.
 * @param handle The handle.
 * @param data The data.
 * @param size Its length in bytes.
 * @return Bytes written; 0 for a file in memory.
 */
int __cdecl cache_Write_520678(void *handle, void *data, unsigned int size);

/**
 * @brief Gives the position.
 * @param handle The handle.
 * @return The position in bytes.
 */
int __cdecl cache_Tell_5206AD(void *handle);

/**
 * @brief Moves the position. In a file in memory it stays between 0 and the size.
 * @param handle The handle.
 * @param offset Distance from the origin.
 * @param origin 0 = start, 1 = position, 2 = end.
 * @return 0 for a file in memory, otherwise the result of the next layer.
 */
int __cdecl cache_Seek_5206EB(void *handle, int offset, int origin);

/**
 * @brief Writes out what the next layer holds back.
 * @param handle The handle.
 * @return 0 for a file in memory, otherwise the result of the next layer.
 */
int __cdecl cache_Flush_52079C(void *handle);

/* ------------------------------------------------------------------ */
/*  Handles and files                                                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Takes a handle out of its list and frees it.
 * @param handle The handle.
 */
void __cdecl cache_FreeData_5207BE(struct cache_handle *handle);

/**
 * @brief Drops a file from memory and closes its handle in the next layer. Open handles of the file lose it.
 * @param file The file.
 */
void __cdecl cache_CloseFile_5207F6(struct cache_file_entry *file);

/* ------------------------------------------------------------------ */
/*  Debug service                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Describes the debug service.
 * @param infoType 0 = name, 1 = short description, 2 = long description.
 * @return The text; empty for any other value.
 */
char *__cdecl cache_DebugGetInfo_52089A(int infoType);

/**
 * @brief Sets the debug flags.
 * @param flags Bit 19: log opens and closes; bits 30 and 31: show the files in memory after each of them.
 * @return @p flags.
 */
int __cdecl cache_DebugSetFlags_5208D6(int flags);

/**
 * @brief Gives the debug flags.
 * @return The flags (cache_DebugSetFlags_5208D6).
 */
int __cdecl cache_DebugGetFlags_5208E3(void);

/** @brief Shows the files in memory, the total and the limits on the debug screen, if the flags ask for it. */
void __cdecl cache_DebugDump_5208ED(void);

/* ------------------------------------------------------------------ */
/*  State                                                              */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable cache_ModuleVtable_634C88;
extern struct insane_filio_vtable cache_FilioVtable_634C98;
extern struct cache_debug_vtable cache_DebugVtable_634CB8;

extern struct memory_buffers_vtable *cache_MemoryService_6B9078;
extern struct lec_share *cache_Share_6B9080;
extern struct insane_filio_vtable *cache_FilioService_6B9098;
extern struct virtherc_vtable *cache_DebugService_6B90B0;
extern void *cache_Config_6B90B4;

/** Bytes of all files in memory. A file counts with its full size, also when only some pages are loaded. */
extern int cache_TotalCached_6B907C;

/** Debug flags (cache_DebugSetFlags_5208D6). */
extern int cache_DebugFlags_6B90B8;

/** A file of this size or more is not kept: 2000000 bytes. */
extern int cache_MaxFileSize_634C84;

/** Bytes the cache may hold in all: 5000000. */
extern int cache_MaxCacheSize_634C80;

#ifdef __cplusplus
}
#endif
