#pragma once

/**
 * @file gsys_file_internal.h
 * @brief Private layouts and functions of the File System, not part of the public API.
 */

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>

#include "gsys/file.h"

/** Number of files that can be open at a time. */
#define GSYS_FILE_DESCRIPTOR_COUNT 8

/** Size of the buffer of the base path. */
#define GSYS_FILE_PATH_CAPACITY 260

/** Size of the buffer of a file name. */
#define GSYS_FILE_NAME_CAPACITY 256

/**
 * @brief Slot of an open file. All fields of a free slot are 0.
 */
struct gsys_data_header
{
    char name[GSYS_FILE_NAME_CAPACITY]; /**< File name as given to gsys_OpenFile_589280.            */
    HANDLE file_handle;                 /**< The file in Windows.                                   */
    DWORD file_position;                /**< Last seek result plus the bytes read since. Never used. */
    char allocated;                     /**< 1 = slot in use.                                       */
    char is_open;                       /**< 1 = file_handle is open.                               */
    char mode_read;                     /**< Mode 'r' or '+'.                                       */
    char mode_write;                    /**< Mode 'w' or '+'.                                       */
    char mode_binary;                   /**< Mode 'b', required.                                    */
    char mode_verbose;                  /**< Mode 'v', without effect.                              */
    char reserved_10E;                  /**< Not used.                                              */
    char reserved_10F;                  /**< Not used.                                              */
};

/* These functions take no lock. After the start of the File System the caller holds it. */

/**
 * @brief Find an open file by name, ignoring case.
 * @param fileName Name as given to @ref gsys_OpenFile_589280.
 * @return The slot, or NULL.
 */
struct gsys_data_header *__cdecl gsys_FindOpenFile_5895B0(const char *fileName);

/**
 * @brief Take a free slot and store a name in it.
 * @param header_name The name, at most 255 characters; a longer one is cut.
 * @return The slot, or NULL when all are in use.
 */
struct gsys_data_header *__cdecl gsys_AllocDataHeader_589610(const char *header_name);

/**
 * @brief Set all fields of a slot to 0, which makes it free.
 * @param header The slot. Its file must be closed already.
 */
void __cdecl gsys_ClearDataHeader_589670(struct gsys_data_header *header);

/**
 * @brief Read from a position of a file, in one step: no other thread moves the position in between.
 * @param header The file.
 * @param position First byte, from the start of the file.
 * @param buffer Receives the data.
 * @param size Number of bytes, 0 or more.
 * @return @ref GSYS_FILE_STATUS_OK, @ref GSYS_FILE_STATUS_SEEK_FAILED when there is no such position, and
 *         @ref GSYS_FILE_STATUS_READ_ERROR when fewer than @p size bytes were read.
 * @details Takes the lock of the File System itself, unlike the functions above.
 */
enum gsys_file_status gsys_ReadFileAt(struct gsys_data_header *header, LONG position, void *buffer, int size);

/**
 * @brief Tell whether the lock of the File System is free.
 * @return false while a thread holds it. After a thread was terminated that can be forever, and a call would not return.
 */
bool gsys_IsFileSystemFree(void);
