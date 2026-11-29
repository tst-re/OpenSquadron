#pragma once

/**
 * @file gsys_file_internal.h
 * @brief Private File System layouts -- not part of the public API.
 *
 * @c sizeof(gsys_data_header) must remain 272 bytes (0x110) to match the
 * original binary; verified via @c _Static_assert in the implementation.
 */

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>
#include <stdint.h>

/** Size of the open-file-descriptor pool. Hard-coded in the original. */
#define GSYS_FILE_DESCRIPTOR_COUNT  8

/** Capacity of the base-path buffer. MAX_PATH is the natural choice. */
#define GSYS_FILE_PATH_CAPACITY     260

/**
 * @brief One entry in the file-descriptor pool.
 *
 * Slot is free iff @c allocated == 0. Slot is usable iff both
 * @c allocated and @c is_open are 1.
 *
 * The mode bitfields are byte-valued flags set by @ref gsys_OpenFile_589280
 * from the mode string ("r", "w", "b", "v", "+").
 */
struct gsys_data_header {
    char   name[256];         /**< File name relative to gsys_Path.           */
    HANDLE file_handle;       /**< Win32 HANDLE (INVALID_HANDLE_VALUE on fail). */
    DWORD  file_position;     /**< Mirror of Win32 position, updated on R/Seek. */
    char   allocated;         /**< 1 = slot in use.                             */
    char   is_open;           /**< 1 = CreateFileA succeeded.                   */
    char   mode_read;         /**< 'r' bit.                                     */
    char   mode_write;        /**< 'w' bit (or '+').                            */
    char   mode_binary;       /**< 'b' bit; required.                           */
    char   mode_verbose;      /**< 'v' bit.                                     */
    char   reserved_10E;      /**< Unused (cleared with the slot).              */
    char   reserved_10F;      /**< Unused (cleared with the slot).              */
};
