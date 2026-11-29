#pragma once

/**
 * @file file.h
 * @brief GSYS File System -- pool-of-8 synchronous file I/O layered over
 *        the Win32 file API.
 *
 * Namespace prefix: gsys_
 * Original source file group: gsys.c (file system sub-group, 0x5891A0 -- 0x589A30)
 *
 * All paths are resolved relative to the @em base path given at
 * @ref gsys_InitializeFileSystem_5891A0 time; a trailing backslash on the
 * base path is stripped. Files are opened through @c CreateFileA with the
 * @c FILE_FLAG_RANDOM_ACCESS attribute set. Every operation serialises
 * against a single internal critical section.
 *
 * Failure semantics: most operations return 0 / NULL on failure. The
 * accompanying failure reason lives in a module-local status variable,
 * retrievable via @ref gsys_GetReadDataHeaderStatus_6E03E8 and enumerated
 * in @ref gsys_file_status.
 *
 * The seek origins are @b not the stdio @c SEEK_SET / @c SEEK_CUR /
 * @c SEEK_END values -- the encoding swaps end and current. Use
 * @ref gsys_seek_origin to avoid confusion.
 */

#include <stdint.h>

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Forward declaration -- callers treat it as opaque. */
struct gsys_data_header;

/* ------------------------------------------------------------------ */
/*  Enums.                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Non-zero values mean the previous operation failed.
 *
 * Written by every file-system function before returning. Read back
 * via @ref gsys_GetReadDataHeaderStatus_6E03E8.
 */
enum gsys_file_status {
    GSYS_FILE_STATUS_OK                = 0,
    GSYS_FILE_STATUS_ALREADY_OPEN      = 1,
    GSYS_FILE_STATUS_NO_SLOT           = 2,  /**< Pool exhausted or OS handle exhausted. */
    GSYS_FILE_STATUS_BAD_MODE          = 3,  /**< Mode string not understood or 'b' missing. */
    GSYS_FILE_STATUS_PATH_NOT_FOUND    = 4,
    GSYS_FILE_STATUS_NOT_OPEN          = 7,  /**< Operation on a closed slot. */
    GSYS_FILE_STATUS_PARTIAL_OR_EOF    = 8,
    GSYS_FILE_STATUS_READ_ERROR        = 9,  /**< Win32 27, 30, 1006, 1392 (OpenFile); a failed ReadFile (non-EOF). */
    GSYS_FILE_STATUS_INVALID_HANDLE    = 10, /**< Header is not in the internal pool. */
    GSYS_FILE_STATUS_SEEK_FAILED       = 11,
    GSYS_FILE_STATUS_WRITE_ERROR       = 13, /**< Win32 29 (ERROR_WRITE_FAULT) from OpenFile. */
    GSYS_FILE_STATUS_UNKNOWN           = 255
};

/**
 * @brief Seek origins accepted by @ref gsys_SeekFile_589740.
 *
 * @warning These values do @b not match the C stdio @c SEEK_* constants.
 * In particular, @c END and @c CURRENT are swapped.
 */
enum gsys_seek_origin {
    GSYS_SEEK_BEGIN   = 0, /**< Offset is absolute from the start of the file.   */
    GSYS_SEEK_END     = 1, /**< Offset is relative to the end of the file.       */
    GSYS_SEEK_CURRENT = 2  /**< Offset is relative to the current cursor.        */
};

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialise the File System.
 * @param basePath Directory used to resolve relative paths. May be empty.
 * @return Always 1.
 * @details Creates the internal critical section, zeroes the descriptor pool, and stores @p basePath
 *          (stripping a trailing backslash if present).
 */
char __stdcall gsys_InitializeFileSystem_5891A0(const char *basePath);

/**
 * @brief Shut down the File System.
 * @details Closes any still-open handles, clears the init flag, tears down the critical section.
 *          Callers must not hold any @c gsys_data_header* across this call.
 */
char gsys_ShutdownFileSystem_589220(void);

/**
 * @brief Whether @ref gsys_InitializeFileSystem_5891A0 has been called.
 */
char gsys_GetFileSystemInitialized_589A30(void);

/* ------------------------------------------------------------------ */
/*  Status accessor (module-level -- reset on every operation).       */
/* ------------------------------------------------------------------ */

/**
 * @brief Read the failure reason for the most recent file-system call.
 */
int gsys_GetReadDataHeaderStatus_6E03E8(void);

/* ------------------------------------------------------------------ */
/*  Descriptor pool operations.                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Open a file.
 * @param fileName Relative path to open.
 * @param mode fopen-style flags: any combination of @c r / @c w / @c v (verbose) / @c + (read+write),
 *       plus @c b.
 * @return Pool descriptor or NULL on failure. Check @ref gsys_GetReadDataHeaderStatus_6E03E8 for the
 *         reason.
 * @details Binary mode (@c 'b') is mandatory.
 */
struct gsys_data_header *__stdcall gsys_OpenFile_589280(char *fileName, const char *mode);

/**
 * @brief Find an already-open descriptor by filename (case-insensitive).
 * @details Used internally by @ref gsys_OpenFile_589280 to reject duplicates. Also exported so higher
 *          layers can poke the pool.
 */
struct gsys_data_header *__cdecl gsys_FindOpenFile_5895B0(const char *fileName);

/**
 * @brief Allocate a free pool slot and stamp its @c name field.
 * @details Part of @ref gsys_OpenFile_589280; exposed for parity.
 */
struct gsys_data_header *__cdecl gsys_AllocDataHeader_589610(const char *header_name);

/**
 * @brief Zero a pool slot, freeing it.
 */
void __cdecl gsys_ClearDataHeader_589670(struct gsys_data_header *header);

/**
 * @brief Close an open file and free its slot.
 */
char __stdcall gsys_CloseFile_589680(struct gsys_data_header *header);

/**
 * @brief Move the file cursor.
 * @param header File descriptor.
 * @param offset Signed byte offset.
 * @param origin One of @ref gsys_seek_origin.
 * @return 1 on success, 0 on failure.
 */
char __stdcall gsys_SeekFile_589740(struct gsys_data_header *header, LONG offset, int origin);

/**
 * @brief Read @p count elements of @p size bytes each from @p header.
 * @param buffer Destination buffer.
 * @param size Bytes per element.
 * @param count Number of elements.
 * @param header Open file descriptor.
 * @return Element count on success, 0 on failure.
 * @details Parameters follow the standard @c fread(ptr, size, nmemb, stream) order. Reads @c size * @c
 *          count bytes into @p buffer and returns the number of complete elements actually read (@c
 *          bytesRead / size).
 */
DWORD __stdcall gsys_ReadFile_589840(LPVOID buffer, int size, int count,
                                      struct gsys_data_header *header);

/**
 * @brief Return the size of an open file in bytes.
 * @details No large-file support -- values above 4 GB are not represented.
 */
DWORD __stdcall gsys_GetFileSize_589980(struct gsys_data_header *header);

#ifdef __cplusplus
}
#endif
