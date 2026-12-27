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
 * the data retrieval thread reads without it. A package is not freed while it does so.
 */

#include <stdbool.h>

#include "gsys/resource.h"

/** Result of @ref gsys_ArchiveCheckFile and @ref gsys_ArchiveRead. */
enum gsys_archive_result
{
    GSYS_ARCHIVE_OK = 0,
    GSYS_ARCHIVE_DAMAGED,     /**< Offset or size of the file is negative or outside the data file. */
    GSYS_ARCHIVE_PACKED,      /**< The file has the compressed form, which is not supported. */
    GSYS_ARCHIVE_SEEK_FAILED, /**< The data file has no such position. */
    GSYS_ARCHIVE_READ_FAILED  /**< Fewer bytes were read than asked for. */
};

/**
 * @brief Read the package dictionary and open the data file.
 * @param directoryFile Name of the dictionary file (DATA.HDR), relative to the base path of the File System.
 * @param resourceFile Name of the data file (DATA.DAT), relative to the same path. It stays open.
 * @return false when a step failed or the size of the dictionary is no multiple of its entries (logged). There is no
 *         dictionary then.
 */
bool gsys_ArchiveOpen(char *directoryFile, char *resourceFile);

/**
 * @brief Close the data file and free the dictionary. The counterpart of @ref gsys_ArchiveOpen.
 * @details No package may be registered: their directories are not freed here.
 */
void gsys_ArchiveClose(void);

/** @brief Mark all package slots as free and use the dictionary @ref gsys_ArchiveOpen read last. */
void gsys_ArchiveReset(void);

/**
 * @brief Read the directory of a package into a free slot.
 * @param resource_name Name of the package in the dictionary; case matters.
 * @return Package slot (0-3), or -1 on failure (logged). No slot and no memory is taken then.
 * @details Refuses a package whose directory is outside the data file or whose tree is damaged, so that a lookup can
 *          follow the tree without checks.
 */
int gsys_ArchiveRegister(const char *resource_name);

/**
 * @brief Tell whether a package slot is in use.
 * @param slotIndex Package slot, below @ref GSYS_RESOURCE_PACKAGE_COUNT.
 * @return true when a package is registered in the slot.
 */
bool gsys_ArchiveIsRegistered(int slotIndex);

/**
 * @brief Name of the package in a slot.
 * @param slotIndex Package slot that is in use.
 * @return The name from the dictionary, valid until the package is unregistered.
 */
const char *gsys_ArchivePackageName(int slotIndex);

/**
 * @brief Free a package slot and its directory. Entries of the package are invalid afterwards.
 * @param slotIndex Package slot that is in use.
 */
void gsys_ArchiveUnregister(int slotIndex);

/**
 * @brief Tell whether an entry is a directory.
 * @param entry Entry of a registered package.
 * @return true for a directory, false for a file.
 */
bool gsys_ArchiveIsDirectory(const struct gsys_resource_entry *entry);

/**
 * @brief Tell whether a file asks for the cache, whatever the caller of a load says.
 * @param entry The file.
 * @return true when every load has to read the file into the cache.
 */
bool gsys_ArchiveWantsCache(const struct gsys_resource_entry *entry);

/**
 * @brief Check that a file can be read, before anything is allocated for it.
 * @param slotIndex Package slot of the entry.
 * @param entry The file, not a directory.
 * @param size Receives the size of the file in bytes, 0 when it cannot be read.
 * @return @ref GSYS_ARCHIVE_OK, @ref GSYS_ARCHIVE_DAMAGED or @ref GSYS_ARCHIVE_PACKED.
 */
enum gsys_archive_result gsys_ArchiveCheckFile(int slotIndex, const struct gsys_resource_entry *entry, int *size);

/**
 * @brief Read a part of a file.
 * @param slotIndex Package slot of the entry.
 * @param entry The file; @ref gsys_ArchiveCheckFile accepted it.
 * @param offset First byte, from the start of the file. Not compared with the size of the file.
 * @param size Number of bytes. Not compared with the size of the file.
 * @param buffer Receives @p size bytes.
 * @return @ref GSYS_ARCHIVE_OK, @ref GSYS_ARCHIVE_SEEK_FAILED or @ref GSYS_ARCHIVE_READ_FAILED.
 */
enum gsys_archive_result gsys_ArchiveRead(int slotIndex, const struct gsys_resource_entry *entry, int offset, int size,
                                          void *buffer);
