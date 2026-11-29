#pragma once

/**
 * @file zlib_gz.h
 * @brief The gzip stream layer of the engine's zlib copy (the part of zlib 1.0.9's
 *        gzio.c that the executable modifies), used by the zfilio module.
 *
 * The compression core (deflate, inflate, crc32) is the stock zlib 1.0.9
 * and comes from the vendored lib/zlib-1.0.9. This layer differs from the
 * stock gzio.c in that every file operation goes through the lower FILIO
 * service (zfilio_FilioService_708690) instead of a C runtime FILE, and in a few
 * details of error handling:
 *   - a read that returns 0 only sets z_eof (no Z_ERRNO is recorded);
 *   - zlib_Destroy_521937 ignores the result of the lower layer's Close and
 *     returns -1 unless errno is ESPIPE;
 *   - zlib_Seek_522148 ignores the result of the lower layer's Seek for a
 *     transparent stream;
 *   - zlib_OpenStream_5211FB returns NULL for a read stream that is not a gzip
 *     file instead of a transparent stream;
 *   - a write stream writes its gzip header with the C runtime fprintf onto the
 *     lower layer's file handle, and zlib_Rewind_52234D uses the C runtime
 *     rewind for a stream that is not gzip; both assume the handle is a FILE
 *     pointer.
 *
 * Original source file: not known (the executable names no source for it).
 */

#include "zlib.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief State of one open gzip stream (100 bytes; same layout as the
 *        stock gz_stream, with @c file holding a lower-layer FILIO handle).
 *
 * Original: gz_stream
 */
typedef struct gz_stream {
    z_stream       stream;       /**< +0x00 zlib stream (56 bytes) */
    int            z_err;        /**< +0x38 error code of the last stream operation */
    int            z_eof;        /**< +0x3C set at the end of the input file */
    void          *file;         /**< +0x40 lower-layer file handle */
    unsigned char *inbuf;        /**< +0x44 input buffer */
    unsigned char *outbuf;       /**< +0x48 output buffer */
    unsigned int   crc;          /**< +0x4C crc32 of the uncompressed data */
    char          *msg;          /**< +0x50 error message */
    char          *path;         /**< +0x54 path name */
    int            transparent;  /**< +0x58 1 if the input is not a gzip file */
    char           mode;         /**< +0x5C 'r' or 'w' */
    int            startpos;     /**< +0x60 start of the compressed data in the file */
} gz_stream;

/** gz_magic: the two gzip magic bytes, as ints. Original: 0x635138. */
extern int zlib_GzMagic_635138[2];

/**
 * @brief Open a gzip file through the lower FILIO layer (gzopen).
 * @param path File path.
 * @param mode fopen-style mode, optionally with a compression level digit and 'f' (filtered) or 'h'
 *       (Huffman only).
 * @return The new stream, or NULL on failure.
 */
gz_stream *__cdecl zlib_OpenFile_5211E4(const char *path, const char *mode);

/**
 * @brief Open a gzip stream (gz_open); see the file comment for the differences from the stock
 *        function.
 * @param path File path.
 * @param mode Mode string.
 * @param fd File descriptor, or -1.
 * @return The stream, or NULL.
 */
gz_stream *__cdecl zlib_OpenStream_5211FB(const char *path, const char *mode, int fd);

/**
 * @brief Read and skip the gzip header of a read stream (check_header).
 * @param s Open read stream.
 */
void __cdecl zlib_CheckHeader_521696(gz_stream *s);

/**
 * @brief Return the next input byte (get_byte), or -1 at the end.
 * @param s Open stream.
 * @return The byte (0..255), or -1.
 */
int __cdecl zlib_GetByte_52188E(gz_stream *s);

/**
 * @brief Free a stream (destroy); normally returns -1 when a file was open.
 * @param s Stream (may be NULL).
 * @return 0, a zlib error code, or -1; -2 for NULL.
 */
int __cdecl zlib_Destroy_521937(gz_stream *s);

/**
 * @brief Read uncompressed bytes from a stream (gzread).
 * @param file Open read stream.
 * @param buf Destination.
 * @param len Number of bytes requested.
 * @return Bytes delivered, 0 at the end, -1 on a data error, or -2.
 */
int __cdecl zlib_Read_521A4B(gz_stream *file, void *buf, unsigned int len);

/**
 * @brief Compress bytes into a write stream (gzwrite).
 * @param stream Open write stream.
 * @param data Input bytes.
 * @param size Number of bytes.
 * @return size minus the bytes left unconsumed, or -2.
 */
int __cdecl zlib_Write_521E08(gz_stream *stream, void *data, unsigned int size);

/**
 * @brief Flush a write stream (gzflush): do_flush, then slot 6 of the lower layer.
 * @param file Open stream.
 * @param flush zlib flush mode (4 = Z_FINISH).
 * @return 0 on success, or a zlib error code.
 */
int __cdecl zlib_Flush_521FB7(gz_stream *file, int flush);

/**
 * @brief Write out the pending compressed data of a write stream (do_flush).
 * @param file Open write stream.
 * @param flush zlib flush mode.
 * @return 0 when z_err is 0 or 1, otherwise z_err; -2 for a stream not open for writing.
 */
int __cdecl zlib_DoFlush_522016(gz_stream *file, int flush);

/**
 * @brief Seek in a stream (gzseek); origin 2 (end) is not supported.
 * @param file Open stream.
 * @param offset Offset.
 * @param whence 0 = absolute, 1 = relative to the current position.
 * @return The new uncompressed position (total_in for a write stream), or -1.
 */
int __cdecl zlib_Seek_522148(gz_stream *file, int offset, int whence);

/**
 * @brief Rewind a read stream to the start of its compressed data (gzrewind).
 * @param stream Open stream.
 * @return 0 or the Seek result, or -1.
 */
int __cdecl zlib_Rewind_52234D(gz_stream *stream);

/**
 * @brief Read a little-endian 32-bit value from the input (getLong).
 * @param s Open stream.
 * @return The value.
 */
unsigned int __cdecl zlib_GetLong_52242B(gz_stream *s);

/**
 * @brief Close a stream (gzclose).
 * @param stream Stream (may be NULL).
 * @return The result of zlib_Destroy_521937, or -2 for NULL.
 */
int __cdecl zlib_Close_5224A2(gz_stream *stream);

/**
 * @brief Write a 32-bit value as four bytes, least significant first (putLong).
 * @param file Lower-layer file handle.
 * @param x Value.
 */
void __cdecl zlib_PutLong_522528(void *file, unsigned int x);

#ifdef __cplusplus
}
#endif
