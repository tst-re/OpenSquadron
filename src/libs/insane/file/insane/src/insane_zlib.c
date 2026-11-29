/**
 * @file insane_zlib.c
 * @brief The gzip stream layer of the engine's zlib copy (see insane/zlib_gz.h).
 *
 * Faithful port of the executable's version of zlib 1.0.9's gzio.c, which does
 * its file I/O through the lower FILIO service. The compression core is the
 * stock zlib 1.0.9 from lib/zlib-1.0.9: the executable's deflate, inflate and
 * crc32 functions are called here by their stock names.
 *
 * Original source file: not known.
 */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "insane/zlib_gz.h"
#include "insane/zfilio.h"
#include "internal/insane_zlib_internal.h"

#define Z_BUFSIZE_ 4096

/** gz_magic. Original: zlib_GzMagic (0x635138). */
int zlib_GzMagic_635138[2] = { 0x1F, 0x8B };

int __cdecl zlib_GetByte_52188E(gz_stream *s)
{
    if (s->z_eof)
        return -1;
    if (!s->stream.avail_in) {
        errno = 0;
        /* no error code is recorded when this read fails (upstream sets Z_ERRNO) */
        s->stream.avail_in = (unsigned int)zfilio_FilioService_708690->Read(s->file, s->inbuf, Z_BUFSIZE_);
        if (!s->stream.avail_in) {
            s->z_eof = 1;
            return -1;
        }
        s->stream.next_in = s->inbuf;
    }
    --s->stream.avail_in;
    return *s->stream.next_in++;
}

unsigned int __cdecl zlib_GetLong_52242B(gz_stream *s)
{
    unsigned int x;
    int          c;

    x = (unsigned int)zlib_GetByte_52188E(s);
    x = ((unsigned int)zlib_GetByte_52188E(s) << 8) + x;
    x = ((unsigned int)zlib_GetByte_52188E(s) << 16) + x;
    c = zlib_GetByte_52188E(s);
    if (c == -1)
        s->z_err = -3;
    return ((unsigned int)c << 24) + x;
}

void __cdecl zlib_PutLong_522528(void *file, unsigned int x)
{
    unsigned char buf[4];
    int           n;

    for (n = 0; n < 4; ++n) {
        buf[0] = (unsigned char)x;
        zfilio_FilioService_708690->Write(file, buf, 1u);
        x >>= 8;
    }
}

void __cdecl zlib_CheckHeader_521696(gz_stream *s)
{
    unsigned int magicIdx;
    unsigned int skipIdx;
    unsigned int crcIdx;
    int          extraLenLow;
    int          extraLen;
    int          method;
    int          magicByte;
    int          nameByte;
    int          commentByte;
    char         flags;

    for (magicIdx = 0; magicIdx < 2; ++magicIdx) {
        magicByte = zlib_GetByte_52188E(s);
        if (magicByte != zlib_GzMagic_635138[magicIdx]) {
            if (magicIdx) {
                ++s->stream.avail_in;
                --s->stream.next_in;
            }
            if (magicByte != -1) {
                ++s->stream.avail_in;
                --s->stream.next_in;
                s->transparent = 1;
            }
            s->z_err = s->stream.avail_in == 0;
            return;
        }
    }
    method = zlib_GetByte_52188E(s);
    flags = (char)zlib_GetByte_52188E(s);
    if (method == 8 && (flags & 0xE0) == 0) {
        for (skipIdx = 0; skipIdx < 6; ++skipIdx)
            (void)zlib_GetByte_52188E(s);
        if ((flags & 4) != 0) {
            extraLenLow = zlib_GetByte_52188E(s);
            extraLen = (zlib_GetByte_52188E(s) << 8) + extraLenLow;
            while (extraLen-- != 0 && zlib_GetByte_52188E(s) != -1)
                ;
        }
        if ((flags & 8) != 0) {
            do
                nameByte = zlib_GetByte_52188E(s);
            while (nameByte && nameByte != -1);
        }
        if ((flags & 0x10) != 0) {
            do
                commentByte = zlib_GetByte_52188E(s);
            while (commentByte && commentByte != -1);
        }
        if ((flags & 2) != 0) {
            for (crcIdx = 0; crcIdx < 2; ++crcIdx)
                (void)zlib_GetByte_52188E(s);
        }
        s->z_err = s->z_eof != 0 ? -3 : 0;
    } else {
        s->z_err = -3;
    }
}

int __cdecl zlib_Destroy_521937(gz_stream *s)
{
    int err = 0;

    if (!s)
        return -2;
    if (s->msg)
        free(s->msg);
    if (s->stream.state) {
        if (s->mode == 'w')
            err = deflateEnd(&s->stream);
        else if (s->mode == 'r')
            err = inflateEnd(&s->stream);
    }
    if (s->file) {
        zfilio_FilioService_708690->Close(s->file);
        /* the result of Close is ignored; the error is set unless errno is ESPIPE (29) */
        if (errno != 29)
            err = -1;
    }
    if (s->z_err < 0)
        err = s->z_err;
    if (s->inbuf)
        free(s->inbuf);
    if (s->outbuf)
        free(s->outbuf);
    if (s->path)
        free(s->path);
    free(s);
    return err;
}

gz_stream *__cdecl zlib_OpenStream_5211FB(const char *path, const char *mode, int fd)
{
    int         level = -1;
    int         strategy = 0;
    int         err;
    char        fmode[80];
    char       *fmodeCursor = fmode;
    const char *modeCursor = mode;
    gz_stream  *s;
    FILE       *fp;
    int         c;

    if (!path || !mode)
        return NULL;
    s = (gz_stream *)malloc(sizeof(gz_stream));
    if (!s)
        return NULL;

    s->stream.zalloc = 0;
    s->stream.zfree = 0;
    s->stream.opaque = 0;
    s->inbuf = 0;
    s->stream.next_in = 0;
    s->outbuf = 0;
    s->stream.next_out = 0;
    s->stream.avail_out = 0;
    s->stream.avail_in = 0;
    s->file = 0;
    s->z_err = 0;
    s->z_eof = 0;
    s->crc = crc32(0L, Z_NULL, 0);
    s->msg = 0;
    s->transparent = 0;

    s->path = (char *)malloc(strlen(path) + 1);
    if (!s->path)
        goto fail;
    strcpy(s->path, path);

    s->mode = 0;
    do {
        if (*modeCursor == 'r')
            s->mode = 'r';
        if (*modeCursor == 'w' || *modeCursor == 'a')
            s->mode = 'w';
        if (*modeCursor < '0' || *modeCursor > '9') {
            if (*modeCursor == 'f')
                strategy = 1;
            else if (*modeCursor == 'h')
                strategy = 2;
            else
                *fmodeCursor++ = *modeCursor;
        } else {
            level = *modeCursor - '0';
        }
        c = *modeCursor++;
    } while (c && fmodeCursor != fmode + sizeof(fmode));
    if (!s->mode)
        goto fail;

    if (s->mode == 'w') {
        err = deflateInit2_(&s->stream, level, 8, -15, 8, strategy, ZLIB_VERSION, (int)sizeof(z_stream));
        s->outbuf = (unsigned char *)malloc(Z_BUFSIZE_);
        s->stream.next_out = s->outbuf;
        if (err || !s->outbuf)
            goto fail;
    } else {
        s->inbuf = (unsigned char *)malloc(Z_BUFSIZE_);
        s->stream.next_in = s->inbuf;
        err = inflateInit2_(&s->stream, -15, ZLIB_VERSION, (int)sizeof(z_stream));
        if (err || !s->inbuf)
            goto fail;
    }
    s->stream.avail_out = Z_BUFSIZE_;
    errno = 0;
    if (fd >= 0)
        fp = _fdopen(fd, fmode);
    else
        fp = (FILE *)zfilio_FilioService_708690->Open(path, fmode); /* upstream: fopen */
    s->file = fp;
    if (!s->file)
        goto fail;

    if (s->mode == 'w') {
        /* CRT fprintf on a lower-layer handle: assumes a FILE pointer
         * (gzip header: magic, method 8, flags 0, mtime 0, xfl 0, OS 11) */
        fprintf((FILE *)s->file, "%c%c%c%c%c%c%c%c%c%c",
                zlib_GzMagic_635138[0], zlib_GzMagic_635138[1], 8, 0, 0, 0, 0, 0, 0, 11);
        s->startpos = 10;
    } else {
        zlib_CheckHeader_521696(s);
        if (s->transparent == 1)
            goto fail; /* not a gzip file: upstream keeps it as a transparent stream */
        s->startpos = zfilio_FilioService_708690->Tell(s->file) - (int)s->stream.avail_in; /* upstream: ftell */
    }
    return s;

fail:
    zlib_Destroy_521937(s);
    return NULL;
}

gz_stream *__cdecl zlib_OpenFile_5211E4(const char *path, const char *mode)
{
    return zlib_OpenStream_5211FB(path, mode, -1);
}

int __cdecl zlib_Read_521A4B(gz_stream *file, void *buf, unsigned int len)
{
    unsigned int   savedTotalOut;
    unsigned int   savedTotalIn;
    unsigned int   n;
    unsigned int   delivered;
    unsigned char *start;
    char          *nextOut;

    start = (unsigned char *)buf;
    if (!file || file->mode != 'r')
        return -2;
    if (file->z_err == -3 || file->z_err == -1)
        return -1;
    if (file->z_err == 1)
        return 0;
    nextOut = (char *)buf;
    file->stream.next_out = (unsigned char *)buf;
    file->stream.avail_out = len;
    for (;;) {
        if (!file->stream.avail_out) {
            file->crc = crc32(file->crc, start, (unsigned int)(file->stream.next_out - start));
            return (int)(len - file->stream.avail_out);
        }
        if (file->transparent)
            break;
        if (!file->stream.avail_in && !file->z_eof) {
            errno = 0;
            file->stream.avail_in = (unsigned int)zfilio_FilioService_708690->Read(file->file, file->inbuf, Z_BUFSIZE_);
            if (!file->stream.avail_in)
                file->z_eof = 1; /* no error code is recorded (upstream sets Z_ERRNO) */
            file->stream.next_in = file->inbuf;
        }
        file->z_err = inflate(&file->stream, 0);
        if (file->z_err == 1) {
            file->crc = crc32(file->crc, start, (unsigned int)(file->stream.next_out - start));
            start = file->stream.next_out;
            if (zlib_GetLong_52242B(file) == file->crc
                && zlib_GetLong_52242B(file) == file->stream.total_out) {
                zlib_CheckHeader_521696(file);
                if (!file->z_err) {
                    savedTotalIn = file->stream.total_in;
                    savedTotalOut = file->stream.total_out;
                    inflateReset(&file->stream);
                    file->stream.total_in = savedTotalIn;
                    file->stream.total_out = savedTotalOut;
                    file->crc = crc32(0L, Z_NULL, 0);
                }
            } else {
                file->z_err = -3;
            }
        }
        if (file->z_err || file->z_eof) {
            file->crc = crc32(file->crc, start, (unsigned int)(file->stream.next_out - start));
            return (int)(len - file->stream.avail_out);
        }
    }

    /* transparent (not gzip): copy the buffered lookahead first, then read the rest directly */
    n = file->stream.avail_in;
    if (n > file->stream.avail_out)
        n = file->stream.avail_out;
    if (n) {
        memcpy(file->stream.next_out, file->stream.next_in, n);
        nextOut = (char *)buf + n;
        file->stream.next_out = (unsigned char *)buf + n;
        file->stream.next_in += n;
        file->stream.avail_out -= n;
        file->stream.avail_in -= n;
    }
    if (file->stream.avail_out)
        file->stream.avail_out -= (unsigned int)zfilio_FilioService_708690->Read(file->file, nextOut, (int)file->stream.avail_out);
    delivered = len - file->stream.avail_out;
    file->stream.total_in += delivered;
    file->stream.total_out += delivered;
    return (int)delivered;
}

int __cdecl zlib_DoFlush_522016(gz_stream *file, int flush)
{
    unsigned int len;
    int          done = 0;

    if (!file || file->mode != 'w')
        return -2;
    file->stream.avail_in = 0;
    do {
        len = Z_BUFSIZE_ - file->stream.avail_out;
        if (len) {
            /* filio->Write instead of fwrite */
            if ((unsigned int)zfilio_FilioService_708690->Write(file->file, file->outbuf, len) != len) {
                file->z_err = -1;
                return -1;
            }
            file->stream.next_out = file->outbuf;
            file->stream.avail_out = Z_BUFSIZE_;
        }
        if (done)
            break;
        file->z_err = deflate(&file->stream, flush);
        if (!len && file->z_err == -5) /* ignore the second of two consecutive flushes */
            file->z_err = 0;
        done = file->stream.avail_out || file->z_err == 1;
    } while ((unsigned int)file->z_err <= 1u);
    if (file->z_err == 1)
        return 0;
    return file->z_err;
}

int __cdecl zlib_Write_521E08(gz_stream *stream, void *data, unsigned int size)
{
    if (!stream || stream->mode != 'w')
        return -2;
    stream->stream.next_in = (unsigned char *)data;
    stream->stream.avail_in = size;
    while (stream->stream.avail_in) {
        if (!stream->stream.avail_out) {
            stream->stream.next_out = stream->outbuf;
            if ((unsigned int)zfilio_FilioService_708690->Write(stream->file, stream->outbuf, Z_BUFSIZE_) != Z_BUFSIZE_) {
                stream->z_err = -1;
                break;
            }
            stream->stream.avail_out = Z_BUFSIZE_;
        }
        stream->z_err = deflate(&stream->stream, 0);
        if (stream->z_err)
            break;
    }
    stream->crc = crc32(stream->crc, (const unsigned char *)data, size);
    return (int)(size - stream->stream.avail_in);
}

int __cdecl zlib_Flush_521FB7(gz_stream *file, int flush)
{
    int err;

    err = zlib_DoFlush_522016(file, flush);
    if (err)
        return err;
    /* slot 6 of the lower layer: Flush (the generic vtable names it GetSize); the result is ignored */
    (void)zfilio_FilioService_708690->GetSize(file->file);
    if (file->z_err == 1)
        return 0;
    return file->z_err;
}

int __cdecl zlib_Rewind_52234D(gz_stream *stream)
{
    if (!stream || stream->mode != 'r')
        return -1;
    stream->z_err = 0;
    stream->z_eof = 0;
    stream->stream.avail_in = 0;
    stream->stream.next_in = stream->inbuf;
    if (stream->startpos) {
        inflateReset(&stream->stream);
        return zfilio_FilioService_708690->Seek(stream->file, stream->startpos, 0);
    }
    /* not a gzip file: C runtime rewind on the file handle (assumes a FILE pointer) */
    rewind((FILE *)stream->file);
    return 0;
}

int __cdecl zlib_Seek_522148(gz_stream *file, int offset, int whence)
{
    int          chunk;
    int          bytesRead;
    int          writeChunk;
    unsigned int written;

    if (!file || whence == 2 || file->z_err == -1 || file->z_err == -3)
        return -1;
    if (file->mode == 'w') {
        if (!whence)
            offset -= (int)file->stream.total_out;
        if (offset < 0)
            return -1;
        if (!file->inbuf) {
            file->inbuf = (unsigned char *)malloc(Z_BUFSIZE_);
            memset(file->inbuf, 0, Z_BUFSIZE_);
        }
        while (offset > 0) {
            writeChunk = Z_BUFSIZE_;
            if (offset < Z_BUFSIZE_)
                writeChunk = offset;
            written = (unsigned int)zlib_Write_521E08(file, file->inbuf, (unsigned int)writeChunk);
            if (!written)
                return -1;
            offset -= (int)written;
        }
        return (int)file->stream.total_in;
    }

    if (whence == 1)
        offset += (int)file->stream.total_out;
    if (offset < 0)
        return -1;
    if (file->transparent) {
        file->stream.avail_in = 0;
        file->stream.next_in = file->inbuf;
        zfilio_FilioService_708690->Seek(file->file, offset, 0); /* the result is ignored (upstream returns -1 on failure) */
        file->stream.total_out = (unsigned int)offset;
        file->stream.total_in = (unsigned int)offset;
        return offset;
    }
    if ((unsigned int)offset < file->stream.total_out) {
        if (zlib_Rewind_52234D(file) < 0)
            return -1;
    } else {
        offset -= (int)file->stream.total_out;
    }
    if (offset && !file->outbuf)
        file->outbuf = (unsigned char *)malloc(Z_BUFSIZE_);
    while (offset > 0) {
        chunk = Z_BUFSIZE_;
        if (offset < Z_BUFSIZE_)
            chunk = offset;
        bytesRead = zlib_Read_521A4B(file, file->outbuf, (unsigned int)chunk);
        if (bytesRead <= 0)
            return -1;
        offset -= bytesRead;
    }
    return (int)file->stream.total_out;
}

int __cdecl zlib_Close_5224A2(gz_stream *stream)
{
    if (!stream)
        return -2;
    if (stream->mode == 'w' && !zlib_DoFlush_522016(stream, 4)) {
        zlib_PutLong_522528(stream->file, stream->crc);
        zlib_PutLong_522528(stream->file, stream->stream.total_in);
    }
    return zlib_Destroy_521937(stream);
}
