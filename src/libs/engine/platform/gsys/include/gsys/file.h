#pragma once

/**
 * @file file.h
 * @brief GSYS File System: up to 8 open files, read synchronously.
 *
 * The names of files are relative to a base path, which @ref gsys_InitializeFileSystem_5891A0 sets. A call that fails
 * returns 0 or NULL, and @ref gsys_GetReadDataHeaderStatus_6E03E8 gives the reason (@ref gsys_file_status).
 *
 * @note The functions that open, close, seek, read or give a size may be called from any thread. They hold one lock, so
 *       they wait for each other. A seek and the read after it are two calls: threads that share a file need a lock of
 *       their own.
 */

#include <stdint.h>

/* WIN32_LEAN_AND_MEAN is supplied via the project-level PreprocessorDefinitions. */
#include <windows.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** An open file. Callers only pass the pointer on. */
struct gsys_data_header;

/* ------------------------------------------------------------------ */
/*  Enums.                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Result of the last call that opened, closed, moved in, read or measured a file.
 */
enum gsys_file_status
{
    GSYS_FILE_STATUS_OK = 0,
    GSYS_FILE_STATUS_ALREADY_OPEN = 1,   /**< A file of this name is open. */
    GSYS_FILE_STATUS_NO_SLOT = 2,        /**< 8 files are open, or Windows has no handle left. */
    GSYS_FILE_STATUS_BAD_MODE = 3,       /**< The mode string is not valid. */
    GSYS_FILE_STATUS_PATH_NOT_FOUND = 4, /**< No such file, folder or drive, or the path is too long. */
    GSYS_FILE_STATUS_NOT_OPEN = 7,       /**< The file has been closed. */
    GSYS_FILE_STATUS_PARTIAL_OR_EOF = 8, /**< The file ended before the read was complete. */
    GSYS_FILE_STATUS_READ_ERROR = 9, /**< The file or its size cannot be read, or the length to read is not valid. */
    GSYS_FILE_STATUS_INVALID_HANDLE = 10, /**< Not a file of the File System, or an unknown seek origin. */
    GSYS_FILE_STATUS_SEEK_FAILED = 11,    /**< Windows refused the position, e.g. one before the start. */
    GSYS_FILE_STATUS_WRITE_ERROR = 13,    /**< Windows reported a write fault when the file was opened. */
    GSYS_FILE_STATUS_UNKNOWN = 255        /**< Any other error when a file was opened. */
};

/**
 * @brief Seek origins of @ref gsys_SeekFile_589740.
 *
 * @warning These are not the values of the C constants @c SEEK_*: end and current are swapped.
 */
enum gsys_seek_origin
{
    GSYS_SEEK_BEGIN = 0,  /**< From the start of the file.    */
    GSYS_SEEK_END = 1,    /**< From the end of the file.      */
    GSYS_SEEK_CURRENT = 2 /**< From the current position.     */
};

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Start the File System. Every other function here that uses files needs it.
 * @param basePath Folder the names of files are relative to, with or without a backslash at its end, copied. Empty =
 *        the current folder of the process.
 * @return 1 on success. 0 when @p basePath has more than 259 characters, a backslash at its end not counted; the File
 *         System is not started then.
 * @note Must not be called while the File System is started.
 */
char __stdcall gsys_InitializeFileSystem_5891A0(const char *basePath);

/**
 * @brief Close all open files and stop the File System, which must have been started.
 * @return Always 1.
 * @note No other thread may use the File System during or after this call, and the open files are no longer valid.
 */
char gsys_ShutdownFileSystem_589220(void);

/**
 * @brief Tell whether the File System is started.
 * @return 1 between @ref gsys_InitializeFileSystem_5891A0 and @ref gsys_ShutdownFileSystem_589220, else 0.
 */
char gsys_GetFileSystemInitialized_589A30(void);

/* ------------------------------------------------------------------ */
/*  Status.                                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Give the result of the last call that used a file.
 * @return One of @ref gsys_file_status.
 * @note There is one status for all threads, so a call in another thread may have replaced it.
 */
int gsys_GetReadDataHeaderStatus_6E03E8(void);

/* ------------------------------------------------------------------ */
/*  Files.                                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Open a file. Other programs may read it meanwhile, but not write to it.
 * @param fileName Name relative to the base path, at most 255 characters. Base path, backslash and name have at most
 *        259 together. It is only read.
 * @param mode Letters in any order: @c b (required) and at least one of @c r (read), @c w (write) and @c + (both).
 *        @c v is accepted and has no effect. Only reading needs a file that exists. Only writing empties it. Both
 *        creates a missing file and keeps what is in an existing one, unlike @c fopen.
 * @return The open file, or NULL on failure. A name is open only once, whatever its case; another spelling of the same
 *         path is not noticed.
 */
struct gsys_data_header *__stdcall gsys_OpenFile_589280(char *fileName, const char *mode);

/**
 * @brief Close a file.
 * @param header The open file. It is not valid afterwards.
 * @return 1 on success, 0 when @p header is not an open file.
 */
char __stdcall gsys_CloseFile_589680(struct gsys_data_header *header);

/**
 * @brief Move the position of the next read.
 * @param header The open file.
 * @param offset Bytes from @p origin, negative towards the start. A position behind the end of the file is allowed.
 * @param origin One of @ref gsys_seek_origin.
 * @return 1 on success. 0 on failure; the position has not changed then.
 */
char __stdcall gsys_SeekFile_589740(struct gsys_data_header *header, LONG offset, int origin);

/**
 * @brief Read from the current position and move it behind the bytes read.
 * @param buffer Receives the data; room for @p size * @p count bytes.
 * @param size Bytes of one element, not negative.
 * @param count Number of elements, not negative. @p size * @p count must fit an int.
 * @param header The open file.
 * @return The number of whole elements read. When it is less than @p count, the status tells the end of the file from
 *         an error. When the last element is cut, @p buffer still holds its first bytes. 0 with
 *         @c GSYS_FILE_STATUS_OK when @p size or @p count is 0.
 */
DWORD __stdcall gsys_ReadFile_589840(LPVOID buffer, int size, int count, struct gsys_data_header *header);

/**
 * @brief Give the size of a file.
 * @param header The open file.
 * @return The size in bytes, 0 for an empty file or on failure; the status tells the two apart. Files of 4 GB or more
 *         are not supported.
 */
DWORD __stdcall gsys_GetFileSize_589980(struct gsys_data_header *header);

#ifdef __cplusplus
}
#endif
