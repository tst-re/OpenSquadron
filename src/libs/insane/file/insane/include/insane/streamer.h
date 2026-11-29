#pragma once

/**
 * @file streamer.h
 * @brief INSANE Streamer module -- circular-buffer CD streaming on
 *        top of a lower FILIO layer.
 *
 * Registers @c STREAMER=insane_streamer with an 8-slot service vtable
 * and depends on @c MEMORY.workspace (for handle + buffer allocation)
 * and @c FILIO.io (the lower FILIO that serves bytes). The binary's
 * @c "STREAMER.spooler" alias is the config-driven public name other
 * modules use when looking the service up.
 *
 * Usage pattern (from animplay):
 *   1. @c Open(outHandle, bufferSize, extraSize)
 *   2. @c SetSource(handle, path, startOffset) -- validates path, marks pending
 *   3. @c FillBuffer(handle, maxBytes) -- on first call triggers CheckPending
 *      which opens the FILIO and seeks to aligned start; on subsequent calls
 *      pulls more bytes into the circular buffer
 *   4. @c GetChunk(handle, size) -- returns pointer to next @p size bytes
 *      inside the circular buffer (or NULL if not yet available)
 *   5. @c Reset(handle) / @c Close(handle)
 *
 * Synchronous design: despite the "streaming" name, Streamer does not
 * use @c TIMER=insane or any worker thread. All FILIO reads happen on
 * the caller's thread; the circular buffer is just a convenience for
 * code that consumes fixed-size frames. The @c streamer_BufferLock
 * module global is a plain @c int re-entrance guard inside
 * @c GetChunk, not a platform mutex.
 *
 * Namespace prefix: streamer_ (module functions), insane_ (Init entry)
 * Original source file: CDSTREAM.C (literal
 * @c "D:\\Scoundrel\\Libs\\insane\\source\\FILE\\Cdstream.c" is the
 * alloc-site label inside the binary; the module's namespace prefix
 * @c streamer_ comes from the service name @c STREAMER=insane_streamer.)
 */

#include "lecshare/types.h"
#include "insane/filio.h"
#include "insane/memory.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief 272-byte stream state. Allocated by @ref streamer_Open_51D6FD
 *        from @c MEMORY.workspace.
 *
 * Original layout: @c streamer_handle (@c Rogue Squadron.EXE typelib
 * index 224). Field offsets are binary-significant and guarded by
 * @c _Static_assert in the internal header.
 */
struct streamer_handle {
    void *dataBuffer;               /* 0x00 -- head of raw byte buffer */
    void *readBufferStart;          /* 0x04 -- end-of-buffer sentinel (dataBuffer + alignedBufferSize) */
    int   alignedBufferSize;        /* 0x08 -- bufferSize rounded down to 2048 */
    int   extraSize;                /* 0x0C -- user-requested padding beyond alignedBufferSize */
    int   lockCount;                /* 0x10 -- CheckPending re-entry counter */
    int   dataAvailable;            /* 0x14 -- pending data ready for consumption */
    int   ready;                    /* 0x18 -- FillBuffer has pumped enough bytes */
    void *savedWriteCursor;         /* 0x1C -- write cursor snapshot at first pending-resolve */
    int   offsetRemainder;          /* 0x20 -- startOffset & 0x7FF (intra-sector skip) */
    void *writeCursor;              /* 0x24 -- current write position in circular buffer */
    void *readCursor;               /* 0x28 -- current read position in circular buffer */
    int   readSize;                 /* 0x2C -- bytes reserved for next GetChunk advance */
    void *fileHandle;               /* 0x30 -- lower-FILIO handle */
    int   bytesRead;                /* 0x34 -- absolute file offset consumed so far */
    int   fileSize;                 /* 0x38 -- set by CheckPending via FILIO Seek(0, 2) + Tell */
    char  filename[200];            /* 0x3C..0x103 */
    int   startOffset;              /* 0x104 -- user-requested absolute start byte */
    int   pending;                  /* 0x108 -- SetSource has queued an open */
    int (__cdecl *errorCallback)(int kind, char *filename); /* 0x10C */
};

/**
 * @brief 8-slot service vtable published as @c STREAMER=insane_streamer.
 *
 * Original layout: @c streamer_vtable (typelib index 223). Slot
 * signatures match the decompiler type post-5.2 recon rename pass.
 */
struct streamer_vtable {
    int   (__cdecl *Open_51D6FD)         (struct streamer_handle **handle, int bufferSize, int extraSize);
    void  (__cdecl *Close_51D815)        (struct streamer_handle **handle);
    int   (__cdecl *SetSource_51DB06)    (struct streamer_handle  *stream, char *path, int startOffset);
    int   (__cdecl *IsReady_51DD1A)      (struct streamer_handle  *stream);
    void  (__cdecl *FillBuffer_51D92B)   (struct streamer_handle  *stream, signed int maxBytes);
    int   (__cdecl *GetChunk_51DD4F)     (struct streamer_handle  *stream, int size);
    void  (__cdecl *Reset_51D8AF)        (struct streamer_handle  *stream);
    int   (__cdecl *GetFillPercent_51DF9F)(struct streamer_handle *stream);
};

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Module Init -- registers @c LECMODULE=insane_streamer and @c STREAMER=insane_streamer service
 *        entries.
 * @return Always 0.
 */
int __cdecl streamer_InitStreamerModule_51D5F0(struct lec_share *share, void *param);

/**
 * @brief Unregister both services (returns final Unregister's result).
 */
int streamer_Shutdown_51D631(void);

/**
 * @brief Resolve @c MEMORY.workspace and @c FILIO.io service pointers.
 * @return 0 on success, -1 if either service unavailable (logs via @c lec_Printf).
 */
int streamer_Startup_51D657(void);

/**
 * @brief Release the cached MEMORY + FILIO service pointers.
 */
int streamer_Cleanup_51D6D4(void);

/**
 * @brief Allocate a 272-byte stream state and a data buffer of @p bufferSize + @p extraSize bytes.
 * @param outHandle [out] Set to the new @ref streamer_handle*.
 * @param bufferSize Requested primary-buffer size in bytes. Aligned down to 2048.
 * @param extraSize Additional trailing bytes (for frame-overlap reads).
 * @return 0 on success, -1 if either allocation fails.
 * @details alignedBufferSize is @p bufferSize rounded down to 2048 (a CD sector); the buffer is
 *          allocated with the unrounded @p bufferSize, and only the first alignedBufferSize bytes are
 *          zeroed. Fields written: errorCallback, dataBuffer, alignedBufferSize, extraSize,
 *          readBufferStart, fileHandle, startOffset, pending; the rest is set up by Reset and
 *          SetSource. *outHandle is written only on success. The caller must pair this with @ref
 *          streamer_Close_51D815.
 *
 * Original: CDSTREAM.C
 */
int __cdecl streamer_Open_51D6FD(struct streamer_handle **outHandle, int bufferSize, int extraSize);

/**
 * @brief Release a handle allocated by @ref streamer_Open_51D6FD.
 * @details Closes @c fileHandle (if any), frees @c dataBuffer, frees the state block, and nulls @p
 *          handlePtr. A NULL @p handlePtr returns immediately; @c *handlePtr is not checked for NULL.
 *
 * Original: CDSTREAM.C
 */
void __cdecl streamer_Close_51D815(struct streamer_handle **handlePtr);

/**
 * @brief Register a filename + start offset for later streaming.
 * @details Validates the path by opening + closing it via the lower FILIO; returns -1 (state unchanged)
 *          if the file cannot be opened. On success copies the path into @c stream->filename with
 *          strcpy (no check against the 200-byte field), stores the byte offset in @c
 *          stream->startOffset, and sets @c stream->pending so the next @ref streamer_FillBuffer_51D92B
 *          call actually opens the file and seeks to the aligned start. A NULL @p path clears the
 *          filename without touching FILIO; the pending open then keeps the file that is already open.
 */
int __cdecl streamer_SetSource_51DB06(struct streamer_handle *stream, char *path, int startOffset);

/**
 * @brief Reset buffer state and close @c fileHandle.
 * @details Leaves the state block allocated -- use @ref streamer_Close_51D815 to free. Clears
 *          dataAvailable, ready, readSize, offsetRemainder and lockCount and puts both cursors at
 *          dataBuffer. pending, filename, startOffset, bytesRead, fileSize and savedWriteCursor are
 *          left as they are.
 */
void __cdecl streamer_Reset_51D8AF(struct streamer_handle *stream);

/**
 * @brief Pull up to @p maxBytes from the lower FILIO into the circular buffer.
 * @details Internally calls @ref streamer_CheckPending_51DB85 first to resolve any @c SetSource that
 *          has not yet opened its file. When that call just opened a source the read is capped at @c
 *          stream->extraSize, otherwise at @p maxBytes. @c bytesRead advances by the capped space, not
 *          by the (possibly shorter) read length. A short read seeks back to @c bytesRead and calls the
 *          optional @c stream->errorCallback(0, NULL).
 */
void __cdecl streamer_FillBuffer_51D92B(struct streamer_handle *stream, signed int maxBytes);

/**
 * @brief Resolve any pending @c SetSource: open the lower FILIO, seek to aligned start, snapshot the
 *        write cursor.
 * @return 0 on success, -1 if not pending, -2 if @c errorCallback cancelled the retry loop.
 */
int __cdecl streamer_CheckPending_51DB85(struct streamer_handle *stream);

/**
 * @brief Boolean: @c ready && @c dataAvailable.
 */
int __cdecl streamer_IsReady_51DD1A(struct streamer_handle *stream);

/**
 * @brief Advance @c readCursor by @c readSize and return a pointer to the next @p size bytes as @c int
 *        (cast).
 * @details Returns: - pointer (as @c int) to the requested region on success; - 0 when @p size bytes
 *          just consumed the pending block; - -1 when @c lockCount > 0, no @c fileHandle, @p size is
 *          negative, or not enough data; -2 if @p size > @c extraSize (logs @c "File Streamer: Invalid
 *          frame size %ld"). Guards internal re-entry via the @c streamer_BufferLock global.
 */
int __cdecl streamer_GetChunk_51DD4F(struct streamer_handle *stream, int size);

/**
 * @brief Consume the pending block: clear flags, reset readCursor to the saved write-cursor snapshot.
 * @return 0 on success, -1 if no data was pending.
 */
int __cdecl streamer_ConsumeReady_51DEFF(struct streamer_handle *stream);

/**
 * @brief Check whether @p size bytes are linearly available from @c readCursor inside the circular
 *        buffer.
 * @return 1 if available, 0 otherwise.
 */
int __cdecl streamer_HasData_51DF47(struct streamer_handle *stream, int size);

/**
 * @brief Buffer fill percentage (0-100).
 * @details Returns 100 when there is no @c fileHandle, fewer than 2048 bytes remain in the file, or the
 *          buffer is full.
 */
int __cdecl streamer_GetFillPercent_51DF9F(struct streamer_handle *stream);

/* ------------------------------------------------------------------ */
/*  Module-level data (declared extern; defined in insane_streamer.c)  */
/* ------------------------------------------------------------------ */

/** Original: streamer_ModuleVtable (CDSTREAM.C @ 0x634250). */
extern struct lec_module_vtable streamer_ModuleVtable_634250;

/** Original: streamer_StreamVtable (CDSTREAM.C @ 0x634260). */
extern struct streamer_vtable streamer_StreamVtable_634260;

/** Original: streamer_MemoryService (CDSTREAM.C @ 0x6B8998). */
extern struct memory_buffers_vtable *streamer_MemoryService_6B8998;

/** Original: streamer_Share (CDSTREAM.C @ 0x6B899C). */
extern struct lec_share *streamer_Share_6B899C;

/** Original: streamer_FilioService (CDSTREAM.C @ 0x6B89A0). */
extern struct insane_filio_vtable *streamer_FilioService_6B89A0;

/** Original: streamer_Config (CDSTREAM.C @ 0x6B89A4). */
extern void *streamer_Config_6B89A4;

/**
 * @brief Re-entrance guard inside @ref streamer_GetChunk_51DD4F.
 *        Plain @c int, not a platform mutex.
 * Original: streamer_BufferLock (CDSTREAM.C @ 0x6B89A8).
 */
extern int streamer_BufferLock_6B89A8;

#ifdef __cplusplus
}
#endif
