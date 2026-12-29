/**
 * @file insane_zlib.c
 * @brief The gzip reader and writer of the ZFilio layer: gzio.c of zlib 1.0.9 on top of the next FILIO layer.
 *
 * The code follows gzio.c. The data are compressed and unpacked by the zlib of
 * third_party/zlib-1.0.9. zlib_gz.h names the main differences.
 *
 * Source file of the original: not known.
 */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "insane/zlib_gz.h"
#include "insane/zfilio.h"
#include "internal/insane_zlib_internal.h"

/** Size of the input and the output buffer. */
#define ZLIB_BUFFER_SIZE 4096

/** Bits of the flags byte of the gzip header. */
enum zlib_header_flag
{
    ZLIB_HEADER_CRC = 0x02,
    ZLIB_HEADER_EXTRA = 0x04,
    ZLIB_HEADER_NAME = 0x08,
    ZLIB_HEADER_COMMENT = 0x10,
    ZLIB_HEADER_RESERVED = 0xE0,
};

int zlib_GzMagic_635138[2] = {0x1F, 0x8B};

/* ------------------------------------------------------------------ */
/*  Input                                                              */
/* ------------------------------------------------------------------ */

/* Fills the input buffer, which is empty. At the end of the file it sets z_eof. */
static void zlib_FillInput(gz_stream *gz)
{
    int length;

    errno = 0;
    length = zfilio_FilioService_708690->Read(gz->file, gz->inbuf, ZLIB_BUFFER_SIZE);
    gz->stream.next_in = gz->inbuf;

    /* Guard: a negative result is the end of the file, not a length. */
    if (length <= 0)
    {
        length = 0;
        gz->z_eof = 1;
    }

    gz->stream.avail_in = (uInt)length;
}

int __cdecl zlib_GetByte_52188E(gz_stream *gz)
{
    if (gz->z_eof)
    {
        return -1;
    }

    if (!gz->stream.avail_in)
    {
        zlib_FillInput(gz);

        if (gz->z_eof)
        {
            return -1;
        }
    }

    --gz->stream.avail_in;

    return *gz->stream.next_in++;
}

unsigned int __cdecl zlib_GetLong_52242B(gz_stream *gz)
{
    unsigned int x;
    int c;

    x = (unsigned int)zlib_GetByte_52188E(gz);
    x += (unsigned int)zlib_GetByte_52188E(gz) << 8;
    x += (unsigned int)zlib_GetByte_52188E(gz) << 16;
    c = zlib_GetByte_52188E(gz);

    if (c == -1)
    {
        gz->z_err = Z_DATA_ERROR;
    }

    return x + ((unsigned int)c << 24);
}

/* Skips bytes up to the first 0, or to the end of the file. */
static void zlib_SkipText(gz_stream *gz)
{
    int c;

    do
    {
        c = zlib_GetByte_52188E(gz);
    } while (c != 0 && c != -1);
}

/* Skips @p count bytes, or up to the end of the file. */
static void zlib_SkipBytes(gz_stream *gz, int count)
{
    while (count-- > 0 && zlib_GetByte_52188E(gz) != -1)
    {
    }
}

void __cdecl zlib_CheckHeader_521696(gz_stream *gz)
{
    int magicIdx;
    int magicByte;
    int method;
    int flags;
    int extraLen;

    for (magicIdx = 0; magicIdx < 2; ++magicIdx)
    {
        magicByte = zlib_GetByte_52188E(gz);

        if (magicByte != zlib_GzMagic_635138[magicIdx])
        {
            /* The bytes go back into the input buffer. When it was filled between the two, or the file ended, next_in is
             * then before the buffer; every caller drops the input of such a stream. */
            if (magicIdx != 0)
            {
                ++gz->stream.avail_in;
                --gz->stream.next_in;
            }

            if (magicByte != -1)
            {
                ++gz->stream.avail_in;
                --gz->stream.next_in;
            }

            /* Port change: the first of the two bytes alone is no header either. */
            gz->transparent = magicIdx != 0 || magicByte != -1;

            gz->z_err = gz->stream.avail_in ? Z_OK : Z_STREAM_END;
            return;
        }
    }

    method = zlib_GetByte_52188E(gz);
    flags = zlib_GetByte_52188E(gz);

    if (method != Z_DEFLATED || (flags & ZLIB_HEADER_RESERVED) != 0)
    {
        gz->z_err = Z_DATA_ERROR;
        return;
    }

    /* Time, extra flags and operating system. */
    zlib_SkipBytes(gz, 6);

    if ((flags & ZLIB_HEADER_EXTRA) != 0)
    {
        /* At the end of the file the length is wrong, and nothing is left to skip. */
        extraLen = zlib_GetByte_52188E(gz);
        extraLen += zlib_GetByte_52188E(gz) * 256;
        zlib_SkipBytes(gz, extraLen);
    }

    if ((flags & ZLIB_HEADER_NAME) != 0)
    {
        zlib_SkipText(gz);
    }

    if ((flags & ZLIB_HEADER_COMMENT) != 0)
    {
        zlib_SkipText(gz);
    }

    if ((flags & ZLIB_HEADER_CRC) != 0)
    {
        zlib_SkipBytes(gz, 2);
    }

    gz->z_err = gz->z_eof ? Z_DATA_ERROR : Z_OK;
}

/* ------------------------------------------------------------------ */
/*  Open and Close                                                     */
/* ------------------------------------------------------------------ */

int __cdecl zlib_Destroy_521937(gz_stream *gz)
{
    int err = Z_OK;

    if (!gz)
    {
        return Z_STREAM_ERROR;
    }

    free(gz->msg);

    if (gz->stream.state)
    {
        if (gz->mode == 'w')
        {
            err = deflateEnd(&gz->stream);
        }
        else if (gz->mode == 'r')
        {
            err = inflateEnd(&gz->stream);
        }
    }

    if (gz->file)
    {
        /* The result of Close means nothing. */
        zfilio_FilioService_708690->Close(gz->file);

        if (errno != ESPIPE)
        {
            err = Z_ERRNO;
        }
    }

    if (gz->z_err < 0)
    {
        err = gz->z_err;
    }

    free(gz->inbuf);
    free(gz->outbuf);
    free(gz->path);
    free(gz);

    return err;
}

gz_stream *__cdecl zlib_OpenStream_5211FB(const char *path, const char *mode, int fd)
{
    int level = Z_DEFAULT_COMPRESSION;
    int strategy = Z_DEFAULT_STRATEGY;
    int err;
    char fmode[80];
    char *fmodeCursor = fmode;
    const char *modeCursor = mode;
    gz_stream *gz;
    int modeChar;

    if (!path || !mode)
    {
        return NULL;
    }

    gz = (gz_stream *)malloc(sizeof(gz_stream));

    if (!gz)
    {
        return NULL;
    }

    /* Guard: zlib_Destroy_521937 reads both, also when the stream does not get further. */
    gz->stream.state = NULL;
    gz->mode = 0;

    gz->stream.zalloc = NULL;
    gz->stream.zfree = NULL;
    gz->stream.opaque = NULL;
    gz->stream.next_in = NULL;
    gz->stream.next_out = NULL;
    gz->stream.avail_in = 0;
    gz->stream.avail_out = 0;
    gz->inbuf = NULL;
    gz->outbuf = NULL;
    gz->file = NULL;
    gz->z_err = Z_OK;
    gz->z_eof = 0;
    gz->crc = crc32(0, NULL, 0);
    gz->msg = NULL;
    gz->transparent = 0;

    gz->path = (char *)malloc(strlen(path) + 1);

    if (!gz->path)
    {
        goto fail;
    }

    strcpy(gz->path, path);

    /* fmode gets the mode without the compression level and the strategy. */
    do
    {
        if (*modeCursor == 'r')
        {
            gz->mode = 'r';
        }

        if (*modeCursor == 'w' || *modeCursor == 'a')
        {
            gz->mode = 'w';
        }

        if (*modeCursor >= '0' && *modeCursor <= '9')
        {
            level = *modeCursor - '0';
        }
        else if (*modeCursor == 'f')
        {
            strategy = Z_FILTERED;
        }
        else if (*modeCursor == 'h')
        {
            strategy = Z_HUFFMAN_ONLY;
        }
        else
        {
            *fmodeCursor++ = *modeCursor;
        }

        modeChar = *modeCursor++;
    } while (modeChar && fmodeCursor != fmode + sizeof(fmode));

    if (!gz->mode)
    {
        goto fail;
    }

    /* Negative window bits: the data have no zlib header. */
    if (gz->mode == 'w')
    {
        err = deflateInit2(&gz->stream, level, Z_DEFLATED, -MAX_WBITS, 8, strategy);
        gz->outbuf = (unsigned char *)malloc(ZLIB_BUFFER_SIZE);
        gz->stream.next_out = gz->outbuf;

        if (err || !gz->outbuf)
        {
            goto fail;
        }
    }
    else
    {
        gz->inbuf = (unsigned char *)malloc(ZLIB_BUFFER_SIZE);
        gz->stream.next_in = gz->inbuf;
        err = inflateInit2(&gz->stream, -MAX_WBITS);

        if (err || !gz->inbuf)
        {
            goto fail;
        }
    }

    gz->stream.avail_out = ZLIB_BUFFER_SIZE;
    errno = 0;
    gz->file = fd >= 0 ? (void *)_fdopen(fd, fmode) : zfilio_FilioService_708690->Open(path, fmode);

    if (!gz->file)
    {
        goto fail;
    }

    if (gz->mode == 'w')
    {
        /* This takes the handle of the next layer for a FILE. Nothing opens a file for writing here. */
        fprintf((FILE *)gz->file, "%c%c%c%c%c%c%c%c%c%c", zlib_GzMagic_635138[0], zlib_GzMagic_635138[1], Z_DEFLATED, 0,
                0, 0, 0, 0, 0, 11);
        gz->startpos = 10;
    }
    else
    {
        zlib_CheckHeader_521696(gz);

        if (gz->transparent)
        {
            goto fail;
        }

        gz->startpos = zfilio_FilioService_708690->Tell(gz->file) - (int)gz->stream.avail_in;
    }

    return gz;

fail:
    zlib_Destroy_521937(gz);

    return NULL;
}

gz_stream *__cdecl zlib_OpenFile_5211E4(const char *path, const char *mode)
{
    return zlib_OpenStream_5211FB(path, mode, -1);
}

int __cdecl zlib_Close_5224A2(gz_stream *gz)
{
    if (!gz)
    {
        return Z_STREAM_ERROR;
    }

    if (gz->mode == 'w' && zlib_DoFlush_522016(gz, Z_FINISH) == Z_OK)
    {
        zlib_PutLong_522528(gz->file, gz->crc);
        zlib_PutLong_522528(gz->file, gz->stream.total_in);
    }

    return zlib_Destroy_521937(gz);
}

/* ------------------------------------------------------------------ */
/*  Reading                                                            */
/* ------------------------------------------------------------------ */

/* Reads from a file that is not packed. ZFilio opens such a file in the next layer, so nothing comes here. */
static int zlib_ReadTransparent(gz_stream *gz, unsigned char *buf, unsigned int len)
{
    unsigned int n = gz->stream.avail_in < len ? gz->stream.avail_in : len;

    /* First the bytes that are in the input buffer. */
    if (n)
    {
        memcpy(buf, gz->stream.next_in, n);
        gz->stream.next_in += n;
        gz->stream.avail_in -= n;
    }

    if (n < len)
    {
        n += (unsigned int)zfilio_FilioService_708690->Read(gz->file, buf + n, (int)(len - n));
    }

    gz->stream.total_in += n;
    gz->stream.total_out += n;

    return (int)n;
}

/* Checks the end of a member, and starts the next one when the file has another. */
static void zlib_FinishMember(gz_stream *gz)
{
    uLong savedTotalIn;
    uLong savedTotalOut;

    if (zlib_GetLong_52242B(gz) != gz->crc)
    {
        gz->z_err = Z_DATA_ERROR;
        return;
    }

    /* Port change: the length is not compared. It is that of the member, and total_out that of all members so far, so
     * the original stopped after the second member. */
    zlib_GetLong_52242B(gz);
    zlib_CheckHeader_521696(gz);

    /* Port change: bytes behind the last member are left out. The original gave them as data. */
    if (gz->transparent)
    {
        gz->transparent = 0;
        gz->stream.avail_in = 0;
        gz->stream.next_in = gz->inbuf;
        gz->z_err = Z_STREAM_END;
    }

    if (gz->z_err == Z_OK)
    {
        savedTotalIn = gz->stream.total_in;
        savedTotalOut = gz->stream.total_out;
        inflateReset(&gz->stream);
        gz->stream.total_in = savedTotalIn;
        gz->stream.total_out = savedTotalOut;
        gz->crc = crc32(0, NULL, 0);
    }
}

int __cdecl zlib_Read_521A4B(gz_stream *gz, void *buf, unsigned int len)
{
    unsigned char *start = (unsigned char *)buf;

    if (!gz || gz->mode != 'r')
    {
        return Z_STREAM_ERROR;
    }

    if (gz->z_err == Z_DATA_ERROR || gz->z_err == Z_ERRNO)
    {
        return -1;
    }

    if (gz->z_err == Z_STREAM_END)
    {
        return 0;
    }

    gz->stream.next_out = start;
    gz->stream.avail_out = len;

    while (gz->stream.avail_out)
    {
        if (gz->transparent)
        {
            return zlib_ReadTransparent(gz, start, len);
        }

        if (!gz->stream.avail_in && !gz->z_eof)
        {
            zlib_FillInput(gz);
        }

        gz->z_err = inflate(&gz->stream, Z_NO_FLUSH);

        if (gz->z_err == Z_STREAM_END)
        {
            gz->crc = crc32(gz->crc, start, (uInt)(gz->stream.next_out - start));
            start = gz->stream.next_out;
            zlib_FinishMember(gz);
        }

        if (gz->z_err != Z_OK || gz->z_eof)
        {
            break;
        }
    }

    gz->crc = crc32(gz->crc, start, (uInt)(gz->stream.next_out - start));

    return (int)(len - gz->stream.avail_out);
}

int __cdecl zlib_Rewind_52234D(gz_stream *gz)
{
    int result;

    if (!gz || gz->mode != 'r')
    {
        return -1;
    }

    gz->z_err = Z_OK;
    gz->z_eof = 0;
    gz->stream.avail_in = 0;
    gz->stream.next_in = gz->inbuf;
    inflateReset(&gz->stream);

    /* Guard: the checksum starts again too. Otherwise the file counts as damaged at its end. */
    gz->crc = crc32(0, NULL, 0);

    /* Port change: also with startpos 0, where the original called rewind of the C runtime. */
    result = zfilio_FilioService_708690->Seek(gz->file, gz->startpos, 0);

    /* Guard: the next layer is at an unknown position, so nothing can be read before the next seek. */
    if (result < 0)
    {
        gz->z_err = Z_ERRNO;
    }

    return result;
}

/* Moves a stream open for writing forward, by writing zeros. */
static int zlib_SeekForWriting(gz_stream *gz, int offset, int whence)
{
    int writeChunk;
    int written;

    if (gz->z_err == Z_ERRNO || gz->z_err == Z_DATA_ERROR)
    {
        return -1;
    }

    if (whence == 0)
    {
        offset -= (int)gz->stream.total_out;
    }

    if (offset < 0)
    {
        return -1;
    }

    if (!gz->inbuf)
    {
        gz->inbuf = (unsigned char *)malloc(ZLIB_BUFFER_SIZE);

        /* Guard: without memory the seek fails. */
        if (!gz->inbuf)
        {
            return -1;
        }

        memset(gz->inbuf, 0, ZLIB_BUFFER_SIZE);
    }

    while (offset > 0)
    {
        writeChunk = offset < ZLIB_BUFFER_SIZE ? offset : ZLIB_BUFFER_SIZE;
        written = zlib_Write_521E08(gz, gz->inbuf, (unsigned int)writeChunk);

        if (!written)
        {
            return -1;
        }

        offset -= written;
    }

    return (int)gz->stream.total_in;
}

int __cdecl zlib_Seek_522148(gz_stream *gz, int offset, int whence)
{
    int chunk;
    int bytesRead;

    if (!gz || whence == 2)
    {
        return -1;
    }

    if (gz->mode == 'w')
    {
        return zlib_SeekForWriting(gz, offset, whence);
    }

    if (whence == 1)
    {
        offset += (int)gz->stream.total_out;
    }

    if (offset < 0)
    {
        return -1;
    }

    if (gz->transparent)
    {
        gz->stream.avail_in = 0;
        gz->stream.next_in = gz->inbuf;
        zfilio_FilioService_708690->Seek(gz->file, offset, 0);
        gz->stream.total_out = (uLong)offset;
        gz->stream.total_in = (uLong)offset;

        return offset;
    }

    /* A position before the present one is reached from the start. */
    /* Guard: also in a damaged file, where the original refused every seek, and always after a seek that failed. */
    if ((uLong)offset < gz->stream.total_out || gz->z_err == Z_ERRNO)
    {
        if (zlib_Rewind_52234D(gz) < 0)
        {
            return -1;
        }
    }
    else if (gz->z_err == Z_DATA_ERROR)
    {
        return -1;
    }
    else
    {
        offset -= (int)gz->stream.total_out;
    }

    /* The bytes in between are unpacked and dropped. */
    if (offset && !gz->outbuf)
    {
        gz->outbuf = (unsigned char *)malloc(ZLIB_BUFFER_SIZE);

        /* Guard: without memory the seek fails. */
        if (!gz->outbuf)
        {
            return -1;
        }
    }

    while (offset > 0)
    {
        chunk = offset < ZLIB_BUFFER_SIZE ? offset : ZLIB_BUFFER_SIZE;
        bytesRead = zlib_Read_521A4B(gz, gz->outbuf, (unsigned int)chunk);

        if (bytesRead <= 0)
        {
            return -1;
        }

        offset -= bytesRead;
    }

    return (int)gz->stream.total_out;
}

/* ------------------------------------------------------------------ */
/*  Writing: nothing in the game reaches it                            */
/* ------------------------------------------------------------------ */

void __cdecl zlib_PutLong_522528(void *file, unsigned int x)
{
    unsigned char buf;
    int n;

    for (n = 0; n < 4; ++n)
    {
        buf = (unsigned char)x;
        zfilio_FilioService_708690->Write(file, &buf, 1);
        x >>= 8;
    }
}

int __cdecl zlib_Write_521E08(gz_stream *gz, void *data, unsigned int size)
{
    if (!gz || gz->mode != 'w')
    {
        return Z_STREAM_ERROR;
    }

    gz->stream.next_in = (unsigned char *)data;
    gz->stream.avail_in = size;

    while (gz->stream.avail_in)
    {
        if (!gz->stream.avail_out)
        {
            gz->stream.next_out = gz->outbuf;

            if (zfilio_FilioService_708690->Write(gz->file, gz->outbuf, ZLIB_BUFFER_SIZE) != ZLIB_BUFFER_SIZE)
            {
                gz->z_err = Z_ERRNO;
                break;
            }

            gz->stream.avail_out = ZLIB_BUFFER_SIZE;
        }

        gz->z_err = deflate(&gz->stream, Z_NO_FLUSH);

        if (gz->z_err != Z_OK)
        {
            break;
        }
    }

    gz->crc = crc32(gz->crc, (const unsigned char *)data, size);

    return (int)(size - gz->stream.avail_in);
}

int __cdecl zlib_DoFlush_522016(gz_stream *gz, int flush)
{
    unsigned int len;
    int done = 0;

    if (!gz || gz->mode != 'w')
    {
        return Z_STREAM_ERROR;
    }

    gz->stream.avail_in = 0;

    do
    {
        len = ZLIB_BUFFER_SIZE - gz->stream.avail_out;

        if (len)
        {
            if ((unsigned int)zfilio_FilioService_708690->Write(gz->file, gz->outbuf, len) != len)
            {
                gz->z_err = Z_ERRNO;

                return Z_ERRNO;
            }

            gz->stream.next_out = gz->outbuf;
            gz->stream.avail_out = ZLIB_BUFFER_SIZE;
        }

        if (done)
        {
            break;
        }

        gz->z_err = deflate(&gz->stream, flush);

        /* The second of two flushes in a row has nothing to do. */
        if (!len && gz->z_err == Z_BUF_ERROR)
        {
            gz->z_err = Z_OK;
        }

        done = gz->stream.avail_out || gz->z_err == Z_STREAM_END;
    } while (gz->z_err == Z_OK || gz->z_err == Z_STREAM_END);

    return gz->z_err == Z_STREAM_END ? Z_OK : gz->z_err;
}

int __cdecl zlib_Flush_521FB7(gz_stream *gz, int flush)
{
    int err = zlib_DoFlush_522016(gz, flush);

    if (err)
    {
        return err;
    }

    zfilio_FilioService_708690->Flush(gz->file);

    return gz->z_err == Z_STREAM_END ? Z_OK : gz->z_err;
}
