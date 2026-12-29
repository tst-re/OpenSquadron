#pragma once

/**
 * @file zlib_gz.h
 * @brief The gzip reader and writer of the ZFilio layer: gzio.c of zlib 1.0.9 on top of the next FILIO layer.
 *
 * The names in brackets are those of gzio.c. Main differences from it:
 *   - The files are those of the next layer (zfilio_FilioService_708690), not of the C runtime.
 *   - A file that does not start with a gzip header is not opened, except an empty one.
 *   - A read of the next layer that gives nothing or an error is the end of the file.
 *   - The length of a member is not compared, and bytes behind the last member are left out.
 *   - A seek back is possible in a damaged file.
 *   - zlib_Destroy_521937 ignores the result of Close.
 *
 * ZFilio opens files for reading only. The code for writing is that of the original. It writes the header with fprintf,
 * for which the handle of the next layer would have to be a FILE, and nothing reaches it.
 */

#include "zlib.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** An open gzip file (gz_stream), 100 bytes. */
typedef struct gz_stream
{
    z_stream stream;       /**< +0x00, state of zlib; total_out is the position in the unpacked data */
    int z_err;             /**< +0x38, result of the last operation: Z_OK, Z_STREAM_END at the end, or an error */
    int z_eof;             /**< +0x3C, not 0: the next layer has no more data */
    void *file;            /**< +0x40, handle of the next layer */
    unsigned char *inbuf;  /**< +0x44, input buffer */
    unsigned char *outbuf; /**< +0x48, output buffer; for reading only the data a seek drops */
    unsigned int crc;      /**< +0x4C, CRC-32 of the unpacked data of this member */
    char *msg;             /**< +0x50, error message; always NULL */
    char *path;            /**< +0x54, path of the file */
    int transparent;       /**< +0x58, not 0: the data are not packed */
    char mode;             /**< +0x5C, 'r' or 'w' */
    int startpos;          /**< +0x60, offset of the packed data behind the first header */
} gz_stream;

/** The first two bytes of a gzip file (gz_magic). */
extern int zlib_GzMagic_635138[2];

/**
 * @brief Opens a gzip file (gzopen).
 * @param path Path of the file.
 * @param mode Mode of fopen. For writing it may have a compression level, and 'f' or 'h' for the strategy.
 * @return The stream, or NULL: the file cannot be opened or is no gzip file, or memory is missing.
 */
gz_stream *__cdecl zlib_OpenFile_5211E4(const char *path, const char *mode);

/**
 * @brief Opens a gzip file (gz_open).
 * @param path Path of the file.
 * @param mode As for zlib_OpenFile_5211E4.
 * @param fd -1, as every caller passes. A file descriptor of the C runtime would give a FILE, which the next layer
 *        cannot use.
 * @return As for zlib_OpenFile_5211E4.
 */
gz_stream *__cdecl zlib_OpenStream_5211FB(const char *path, const char *mode, int fd);

/**
 * @brief Reads the header of a member (check_header). Sets @c z_err, and @c transparent when there is no header.
 * @param gz Stream open for reading.
 */
void __cdecl zlib_CheckHeader_521696(gz_stream *gz);

/**
 * @brief Reads a byte of the packed file (get_byte).
 * @param gz Stream open for reading.
 * @return The byte, or -1 at the end of the file.
 */
int __cdecl zlib_GetByte_52188E(gz_stream *gz);

/**
 * @brief Closes the file and frees the stream (destroy).
 * @param gz The stream, or NULL.
 * @return A zlib result; -1 for most streams without an error. No caller uses it.
 */
int __cdecl zlib_Destroy_521937(gz_stream *gz);

/**
 * @brief Reads unpacked data (gzread).
 * @param gz Stream open for reading.
 * @param buf Receives the data.
 * @param len Bytes to read.
 * @return Bytes read, 0 at the end, -1 after an error, -2 for a stream that is not open for reading.
 * @details The read that meets an error gives the bytes before it. A file cut in its packed data has no error, only
 *          less data.
 */
int __cdecl zlib_Read_521A4B(gz_stream *gz, void *buf, unsigned int len);

/**
 * @brief Packs data (gzwrite).
 * @param gz Stream open for writing.
 * @param data The bytes.
 * @param size Their number.
 * @return Bytes taken, or -2 for a stream that is not open for writing.
 */
int __cdecl zlib_Write_521E08(gz_stream *gz, void *data, unsigned int size);

/**
 * @brief Writes the packed data and flushes the next layer (gzflush).
 * @param gz Stream open for writing.
 * @param flush Flush mode of deflate.
 * @return 0, or an error of zlib.
 */
int __cdecl zlib_Flush_521FB7(gz_stream *gz, int flush);

/**
 * @brief Writes the packed data (do_flush).
 * @param gz Stream open for writing.
 * @param flush Flush mode of deflate.
 * @return 0, or an error of zlib.
 */
int __cdecl zlib_DoFlush_522016(gz_stream *gz, int flush);

/**
 * @brief Moves the position in the unpacked data (gzseek).
 * @param gz The stream.
 * @param offset Offset from @p whence.
 * @param whence 0 = start, 1 = position.
 * @return The position, or -1.
 * @details For reading, the data up to the position are unpacked and dropped. A position before the present one starts
 *          at the beginning of the file again, also in a damaged file.
 */
int __cdecl zlib_Seek_522148(gz_stream *gz, int offset, int whence);

/**
 * @brief Goes back to the start of the data (gzrewind).
 * @param gz Stream open for reading.
 * @return 0, or a negative number.
 */
int __cdecl zlib_Rewind_52234D(gz_stream *gz);

/**
 * @brief Reads a 32-bit number, lowest byte first (getLong). Sets @c z_err at the end of the file.
 * @param gz Stream open for reading.
 * @return The number.
 */
unsigned int __cdecl zlib_GetLong_52242B(gz_stream *gz);

/**
 * @brief Closes a gzip file (gzclose).
 * @param gz The stream, or NULL.
 * @return As for zlib_Destroy_521937.
 */
int __cdecl zlib_Close_5224A2(gz_stream *gz);

/**
 * @brief Writes a 32-bit number, lowest byte first (putLong).
 * @param file Handle of the next layer.
 * @param x The number.
 */
void __cdecl zlib_PutLong_522528(void *file, unsigned int x);

#ifdef __cplusplus
}
#endif
