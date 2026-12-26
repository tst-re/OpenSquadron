#pragma once

/**
 * @file gsys_archive_internal.h
 * @brief Reader of the DAT/HDR archive, not part of the public API.
 *
 * The only code that knows the format (docs/formats/dat-hdr.md). It holds the package dictionary, the package slots and
 * the open data file. A file of the archive is named by its package slot and its directory entry, which
 * @ref gsys_FindResource_586FF0 and @ref gsys_FindResource_587060 give (resource.h).
 *
 * These functions take no lock. After the start of the resource manager the caller holds the lock of the manager; only
 * the data retrieval thread reads without it.
 */

#include <stdbool.h>

#include "gsys/resource.h"

/** Result of @ref gsys_ArchiveRead. */
enum gsys_archive_result
{
    GSYS_ARCHIVE_OK = 0,
    GSYS_ARCHIVE_SEEK_FAILED, /**< The data file has no such position. */
    GSYS_ARCHIVE_READ_FAILED  /**< Fewer bytes were read than asked for. */
};

/**
 * @brief Read the package dictionary and open the data file.
 * @param directoryFile Name of the dictionary file (DATA.HDR), relative to the base path of the File System.
 * @param resourceFile Name of the data file (DATA.DAT), relative to the same path. It stays open.
 * @return false when a step failed (logged).
 */
bool gsys_ArchiveOpen(char *directoryFile, char *resourceFile);

/** @brief Mark all package slots as free and use the dictionary @ref gsys_ArchiveOpen read last. */
void gsys_ArchiveReset(void);

/**
 * @brief Read the directory of a package into a free slot.
 * @param resource_name Name of the package in the dictionary; case matters.
 * @return Package slot (0-3), or -1 on failure (logged).
 */
int gsys_ArchiveRegister(const char *resource_name);

/**
 * @brief Tell whether a package slot is in use.
 * @param slotIndex Package slot, below @ref GSYS_RESOURCE_PACKAGE_COUNT.
 */
bool gsys_ArchiveIsRegistered(int slotIndex);

/**
 * @brief Free a package slot and its directory. Entries of the package are invalid afterwards.
 * @param slotIndex Package slot that is in use.
 */
void gsys_ArchiveUnregister(int slotIndex);

/** @brief Tell whether an entry is a directory. */
bool gsys_ArchiveIsDirectory(const struct gsys_resource_entry *entry);

/** @brief Tell whether an entry asks for the cache, whatever the caller of a load says. */
bool gsys_ArchiveWantsCache(const struct gsys_resource_entry *entry);

/** @brief Size of a file in bytes, as the archive gives it. */
int gsys_ArchiveGetSize(const struct gsys_resource_entry *entry);

/** @brief Stored size of a file in the compressed form, which is not supported; -1 for a plain file. */
int gsys_ArchiveGetPackedSize(const struct gsys_resource_entry *entry);

/**
 * @brief Read a part of a file.
 * @param slotIndex Package slot of the entry.
 * @param entry The file.
 * @param offset First byte, from the start of the file. Not compared with the size of the file.
 * @param size Number of bytes. Not compared with the size of the file.
 * @param buffer Receives @p size bytes.
 * @return @ref GSYS_ARCHIVE_OK, @ref GSYS_ARCHIVE_SEEK_FAILED or @ref GSYS_ARCHIVE_READ_FAILED.
 */
enum gsys_archive_result gsys_ArchiveRead(int slotIndex, const struct gsys_resource_entry *entry, int offset, int size,
                                          void *buffer);
