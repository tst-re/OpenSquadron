/**
 * @file insane_streamer.c
 * @brief INSANE Streamer module -- circular-buffer CD-streaming on
 *        top of a lower FILIO layer. Registers
 *        @c STREAMER=insane_streamer + @c LECMODULE=insane_streamer.
 *
 * Original source file: CDSTREAM.C (the alloc-site literal
 * @c "D:\\Scoundrel\\Libs\\insane\\source\\FILE\\Cdstream.c" confirms).
 *
 * Faithful-port quirks preserved verbatim:
 *   - MSVC 6 per-function literal pool: two @c "LECMODULE=insane_streamer"
 *     copies (0x634280 / 0x6342D4), two @c "STREAMER=insane_streamer"
 *     copies (0x63429C / 0x6342B8), five @c "Cdstream.c" path copies
 *     per alloc/free call site, and two @c "rb" copies
 *     (0x634468 / 0x63446C). Folded into single writable @c char[]
 *     buffers in the port.
 *   - @c streamer_Cleanup returns @c int although the vtable slot type
 *     is @c void; the caller ignores @c eax.
 *   - @c Close, @c Reset and @c FillBuffer return nothing (their slots
 *     are @c void).
 *   - @c streamer_BufferLock_6B89A8 is a plain @c int re-entrance
 *     guard inside @c GetChunk, not a platform mutex.
 *   - The module requests @c "FILIO.io" -- a config-driven alias, not
 *     the @c "FILIO" type prefix. LecShare resolves this to whichever
 *     concrete FILIO layer (stdio / cache / bundle / zfilio) is
 *     wired under the @c io instance name.
 *   - @c streamer_CheckPending's retry loop around @c FILIO.Open can
 *     reach the @c errorCallback with @c kind == 1; a @c 0 return
 *     from the callback retries, anything else sets @c pending = 0
 *     and returns -2.
 */

#include <string.h>

#include "insane/streamer.h"
#include "internal/insane_streamer_internal.h"

/* ------------------------------------------------------------------ */
/*  Service-name literals (folded duplicates).                         */
/* ------------------------------------------------------------------ */

/* Register/Unregister pairs read the same two strings each; binary
 * has them at different addresses because MSVC 6 pooled per-function.
 * Folded; @c lec_RegisterService trims whitespace in place so storage
 * must be writable. */
static char LECMODULE_INSANE_STREAMER[] = "LECMODULE=insane_streamer";
static char STREAMER_INSANE_STREAMER[]   = "STREAMER=insane_streamer";

/* Startup's GetService inputs. */
static char MEMORY_WORKSPACE[] = "MEMORY.workspace";
static char FILIO_IO[]         = "FILIO.io";

/* Startup failure diagnostics. */
static const char STREAMER_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES[] =
    "Streamer Module: Cannot allocate memory services.";
static const char STREAMER_MODULE_CANNOT_ALLOCATE_FILIO_SERVICES[] =
    "Streamer Module: Cannot allocate filio services.";

/* Error format strings. */
static const char FILE_STREAMER_INVALID_FRAME_SIZE[] =
    "File Streamer:  Invalid frame size %ld";

/* Memory alloc/free call-site labels. The binary has five separate
 * copies of this path literal, one per alloc/free call site.
 * Collapsed to a single constant -- not observable from outside this
 * TU and the logged output is identical. */
static const char CDSTREAM_C[] =
    "D:\\Scoundrel\\Libs\\insane\\source\\FILE\\Cdstream.c";

static char RB_MODE[] = "rb";

/* ------------------------------------------------------------------ */
/*  Module-scope globals.                                              */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable *streamer_MemoryService_6B8998;
struct lec_share             *streamer_Share_6B899C;
struct insane_filio_vtable   *streamer_FilioService_6B89A0;
void                         *streamer_Config_6B89A4;
int                           streamer_BufferLock_6B89A8;

/* ------------------------------------------------------------------ */
/*  Vtables.                                                           */
/* ------------------------------------------------------------------ */

/**
 * Original: streamer_ModuleVtable (CDSTREAM.C @ 0x634250).
 */
struct lec_module_vtable streamer_ModuleVtable_634250 = {
    /* Init     */ &streamer_InitStreamerModule_51D5F0,
    /* Shutdown */ &streamer_Shutdown_51D631,
    /* Startup  */ &streamer_Startup_51D657,
    /* Cleanup  */ (void (__cdecl *)(void))&streamer_Cleanup_51D6D4
};

/**
 * Original: streamer_StreamVtable (CDSTREAM.C @ 0x634260).
 */
struct streamer_vtable streamer_StreamVtable_634260 = {
    &streamer_Open_51D6FD,
    &streamer_Close_51D815,
    &streamer_SetSource_51DB06,
    &streamer_IsReady_51DD1A,
    &streamer_FillBuffer_51D92B,
    &streamer_GetChunk_51DD4F,
    &streamer_Reset_51D8AF,
    &streamer_GetFillPercent_51DF9F
};

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl streamer_InitStreamerModule_51D5F0(struct lec_share *share, void *param) {
    streamer_Share_6B899C = share;
    streamer_Config_6B89A4 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_STREAMER,
                                  &streamer_ModuleVtable_634250);
    streamer_Share_6B899C->RegisterService_50BB16(STREAMER_INSANE_STREAMER,
                                                  &streamer_StreamVtable_634260);
    return 0;
}

int streamer_Shutdown_51D631(void) {
    streamer_Share_6B899C->UnregisterService_50BBDE(STREAMER_INSANE_STREAMER);
    return streamer_Share_6B899C->UnregisterService_50BBDE(LECMODULE_INSANE_STREAMER);
}

int streamer_Startup_51D657(void) {
    streamer_MemoryService_6B8998 = (struct memory_buffers_vtable *)
        streamer_Share_6B899C->GetService_50BC78(MEMORY_WORKSPACE,
                                                 streamer_Config_6B89A4);
    streamer_FilioService_6B89A0 = (struct insane_filio_vtable *)
        streamer_Share_6B899C->GetService_50BC78(FILIO_IO,
                                                 streamer_Config_6B89A4);
    if (streamer_MemoryService_6B8998) {
        if (streamer_FilioService_6B89A0) {
            return 0;
        }
        streamer_Share_6B899C->Printf_50C66C(
            STREAMER_MODULE_CANNOT_ALLOCATE_FILIO_SERVICES);
        return -1;
    }
    streamer_Share_6B899C->Printf_50C66C(
        STREAMER_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES);
    return -1;
}

int streamer_Cleanup_51D6D4(void) {
    streamer_Share_6B899C->ReleaseService_50BDBD(streamer_MemoryService_6B8998);
    return streamer_Share_6B899C->ReleaseService_50BDBD(streamer_FilioService_6B89A0);
}

/* ------------------------------------------------------------------ */
/*  Handle lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl streamer_Open_51D6FD(struct streamer_handle **outHandle,
                                 int bufferSize,
                                 int extraSize) {
    struct streamer_handle *handle;
    int status;

    handle = (struct streamer_handle *)streamer_MemoryService_6B8998
        ->Alloc_55032D(272, CDSTREAM_C, 195);
    status = (handle != NULL) - 1;
    if (handle) {
        handle->errorCallback = NULL;
        handle->dataBuffer = streamer_MemoryService_6B8998
            ->Alloc_55032D(extraSize + bufferSize, CDSTREAM_C, 199);
        status = (handle->dataBuffer != NULL) - 1;
        if (handle->dataBuffer) {
            handle->alignedBufferSize = bufferSize & 0xFFFFF800;
            handle->extraSize = extraSize;
            handle->readBufferStart = (char *)handle->dataBuffer
                                    + handle->alignedBufferSize;
            /* The cursors, flags and counters are not set here: Reset sets
             * them. fileHandle must be cleared because Reset closes it when
             * it is non-zero. */
            handle->fileHandle = NULL;
            handle->startOffset = 0;
            handle->pending = 0;
            memset(handle->dataBuffer, 0, (size_t)handle->alignedBufferSize);
            *outHandle = handle;
        }
        else {
            /* Inner alloc failed -- release the state block. The original
             * body keeps an always-true if (handle) guard here. */
            if (handle) {
                streamer_MemoryService_6B8998
                    ->Free_550477((void *)handle, CDSTREAM_C, 214);
            }
        }
    }
    return status;
}

void __cdecl streamer_Close_51D815(struct streamer_handle **handlePtr) {
    struct streamer_handle *stream;

    if (handlePtr) {
        stream = *handlePtr;
        if ((*handlePtr)->fileHandle) {
            streamer_FilioService_6B89A0->Close(stream->fileHandle);
            stream->fileHandle = NULL;
        }
        if (stream->dataBuffer) {
            streamer_MemoryService_6B8998
                ->Free_550477(stream->dataBuffer, CDSTREAM_C, 239);
        }
        stream->dataBuffer = NULL;
        if (*handlePtr) {
            streamer_MemoryService_6B8998
                ->Free_550477(*handlePtr, CDSTREAM_C, 240);
        }
        *handlePtr = NULL;
    }
}

void __cdecl streamer_Reset_51D8AF(struct streamer_handle *stream) {
    stream->dataAvailable = 0;
    stream->ready = 0;
    stream->writeCursor = stream->dataBuffer;
    stream->readCursor = stream->dataBuffer;
    stream->readSize = 0;
    stream->offsetRemainder = 0;
    if (stream->fileHandle) {
        streamer_FilioService_6B89A0->Close(stream->fileHandle);
        stream->fileHandle = NULL;
    }
    stream->lockCount = 0;
}

/* ------------------------------------------------------------------ */
/*  Source + buffer management.                                        */
/* ------------------------------------------------------------------ */

int __cdecl streamer_SetSource_51DB06(struct streamer_handle *stream,
                                      char *path,
                                      int startOffset) {
    void *probe;

    if (path) {
        probe = streamer_FilioService_6B89A0->Open(path, RB_MODE);
        if (!probe) {
            return -1;
        }
        streamer_FilioService_6B89A0->Close(probe);
        strcpy(stream->filename, path);
    }
    else {
        stream->filename[0] = 0;
    }
    stream->startOffset = startOffset;
    stream->pending = 1;
    return 0;
}

int __cdecl streamer_CheckPending_51DB85(struct streamer_handle *stream) {
    void *file;

    if (!stream->pending) {
        return -1;
    }
    if (stream->filename[0]) {
        while (1) {
            file = streamer_FilioService_6B89A0
                ->Open(stream->filename, RB_MODE);
            if (file) {
                break;
            }
            if (!stream->errorCallback
                || stream->errorCallback(1, stream->filename)) {
                stream->pending = 0;
                return -2;
            }
        }
        if (stream->fileHandle) {
            streamer_FilioService_6B89A0->Close(stream->fileHandle);
            stream->fileHandle = NULL;
        }
        stream->fileHandle = file;
        streamer_FilioService_6B89A0->Seek(stream->fileHandle, 0, 2);
        stream->fileSize = streamer_FilioService_6B89A0->Tell(stream->fileHandle);
    }
    streamer_FilioService_6B89A0->Seek(stream->fileHandle,
                                       stream->startOffset & 0xFFFFF800, 0);
    stream->bytesRead = stream->startOffset & 0xFFFFF800;
    ++stream->lockCount;
    stream->savedWriteCursor = stream->writeCursor;
    stream->offsetRemainder = stream->startOffset & 0x7FF;
    stream->dataAvailable = 1;
    stream->ready = 0;
    --stream->lockCount;
    stream->pending = 0;
    return 0;
}

void __cdecl streamer_FillBuffer_51D92B(struct streamer_handle *stream,
                                        signed int maxBytes) {
    int   justOpened;
    int   space;
    int   readLen;
    char *newWrite;

    justOpened = streamer_CheckPending_51DB85(stream) == 0;
    if (!stream->fileHandle) {
        return;
    }
    if (stream->bytesRead >= stream->fileSize) {
        return;
    }

    if ((char *)stream->readCursor > (char *)stream->writeCursor
        || stream->readCursor == stream->dataBuffer) {
        if (stream->readCursor == stream->dataBuffer
            && (char *)stream->readBufferStart
             - (char *)stream->writeCursor > 2048) {
            space = (int)((char *)stream->readBufferStart
                        - (char *)stream->writeCursor - 2048);
        }
        else {
            space = (int)(((char *)stream->readCursor
                         - (char *)stream->writeCursor - 2048)
                          & (ptrdiff_t)0xFFFFF800);
            if (space < 2048) {
                return;
            }
        }
    }
    else {
        space = (int)((char *)stream->readBufferStart
                    - (char *)stream->writeCursor);
    }

    if (justOpened) {
        if (space > stream->extraSize) {
            space = stream->extraSize;
        }
    }
    else if (space > maxBytes) {
        space = maxBytes;
    }

    if (stream->fileSize - stream->bytesRead >= space) {
        readLen = space;
    }
    else {
        readLen = stream->fileSize - stream->bytesRead;
    }

    if (streamer_FilioService_6B89A0->Read(stream->fileHandle,
                                           stream->writeCursor,
                                           readLen) == readLen) {
        /* advances by the requested space, not by readLen */
        stream->bytesRead += space;
        newWrite = (char *)stream->writeCursor + space;
        if (newWrite >= (char *)stream->readBufferStart) {
            newWrite -= stream->alignedBufferSize;
        }
        stream->writeCursor = newWrite;
        if (stream->dataAvailable) {
            stream->ready = 1;
        }
    }
    else {
        streamer_FilioService_6B89A0->Seek(stream->fileHandle,
                                           stream->bytesRead, 0);
        if (stream->errorCallback) {
            stream->errorCallback(0, NULL);
        }
    }
}

/* ------------------------------------------------------------------ */
/*  Read-side helpers.                                                 */
/* ------------------------------------------------------------------ */

int __cdecl streamer_IsReady_51DD1A(struct streamer_handle *stream) {
    return stream->ready && stream->dataAvailable;
}

int __cdecl streamer_ConsumeReady_51DEFF(struct streamer_handle *stream) {
    if (!stream->dataAvailable) {
        return -1;
    }
    stream->dataAvailable = 0;
    stream->ready = 0;
    stream->readCursor = stream->savedWriteCursor;
    stream->readSize = 0;
    return 0;
}

int __cdecl streamer_HasData_51DF47(struct streamer_handle *stream, int size) {
    if ((char *)stream->readCursor > (char *)stream->writeCursor) {
        if ((char *)stream->writeCursor + stream->alignedBufferSize
            >= (char *)stream->readCursor + size) {
            return 1;
        }
    }
    else if ((char *)stream->writeCursor
             >= (char *)stream->readCursor + size) {
        return 1;
    }
    return 0;
}

int __cdecl streamer_GetChunk_51DD4F(struct streamer_handle *stream, int size) {
    char *firstPtr;
    int   overshoot;

    if (stream->lockCount || !stream->fileHandle) {
        return -1;
    }
    if (size > stream->extraSize) {
        streamer_Share_6B899C->Printf_50C66C(
            FILE_STREAMER_INVALID_FRAME_SIZE, size);
        return -2;
    }

    if (!streamer_BufferLock_6B89A8) {
        stream->readCursor = (char *)stream->readCursor + stream->readSize;
        stream->readSize = 0;
        if ((char *)stream->readCursor >= (char *)stream->readBufferStart) {
            stream->readCursor = (char *)stream->readCursor
                               - stream->alignedBufferSize;
        }
        streamer_BufferLock_6B89A8 = 1;
    }

    if (size < 0) {
        if (stream->dataAvailable) {
            stream->readCursor = stream->savedWriteCursor;
            stream->readSize = 0;
        }
        streamer_BufferLock_6B89A8 = 0;
        return -1;
    }

    if (stream->dataAvailable) {
        streamer_ConsumeReady_51DEFF(stream);
        streamer_BufferLock_6B89A8 = 0;
        return 0;
    }

    if (stream->offsetRemainder) {
        size += stream->offsetRemainder;
    }
    if (!streamer_HasData_51DF47(stream, size)) {
        return -1;
    }

    streamer_BufferLock_6B89A8 = 0;
    stream->readSize = size;
    overshoot = (int)((char *)stream->readCursor + size
                    - (char *)stream->readBufferStart);
    if (overshoot > 0) {
        /* the part that wrapped is mirrored into the overflow area */
        memcpy((char *)stream->readBufferStart,
               (char *)stream->dataBuffer,
               (size_t)overshoot);
    }
    if (stream->dataAvailable || !stream->offsetRemainder) {
        return (int)(intptr_t)stream->readCursor;
    }
    firstPtr = (char *)stream->readCursor + stream->offsetRemainder;
    stream->offsetRemainder = 0;
    return (int)(intptr_t)firstPtr;
}

int __cdecl streamer_GetFillPercent_51DF9F(struct streamer_handle *stream) {
    if (!stream->fileHandle) {
        return 100;
    }
    if (stream->bytesRead >= stream->fileSize - 2048) {
        return 100;
    }
    if ((char *)stream->readCursor > (char *)stream->writeCursor) {
        return 100
             * (int)(stream->alignedBufferSize
                   + (char *)stream->writeCursor
                   - (char *)stream->readCursor)
             / stream->alignedBufferSize;
    }
    return 100
         * (int)((char *)stream->writeCursor - (char *)stream->readCursor)
         / stream->alignedBufferSize;
}
