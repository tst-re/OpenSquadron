#pragma once

/**
 * @file streamer.h
 * @brief The streamer: reads a file through FILIO into a ring buffer and gives it out in parts.
 *
 * The animation player reads the films of the menu with it. The module registers the service
 * @c STREAMER=insane_streamer. It uses @c MEMORY.workspace and the FILIO layer @c FILIO.io, which is ZFilio in the
 * game.
 *
 * A caller opens a stream and sets a source. It then calls FillBuffer again and again, which reads some more of the
 * file, and GetChunk, which gives the next part. All reads happen in the thread of the caller; the streamer has no
 * thread and no timer.
 *
 * docs/architecture/insane/filio.md describes the ring.
 */

#include "insane/filio.h"
#include "insane/memory.h"
#include "lecshare/types.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief A stream. Allocated by @ref streamer_Open_51D6FD, together with its ring.
 *
 * The data lies between @c readCursor and @c writeCursor and goes over the end of the ring to its start. Behind the
 * ring there is room for a part that does so: GetChunk copies the rest of it there.
 */
struct streamer_handle
{
    void *dataBuffer;   /**< +0x00 Start of the ring. */
    void *ringEnd;      /**< +0x04 End of the ring, and start of the room behind it. */
    int ringSize;       /**< +0x08 Size of the ring: a multiple of 2048. */
    int maxPartSize;    /**< +0x0C Largest part, and size of the room behind the ring. */
    int lockCount;      /**< +0x10 Not 0 while the fields of a new source are set. */
    int newSource;      /**< +0x14 A source was opened, and GetChunk has not begun it yet. */
    int ready;          /**< +0x18 The new source can begin: it has data, or it is empty. */
    void *sourceCursor; /**< +0x1C Place in the ring where the new source begins. */
    int skipBytes;      /**< +0x20 Bytes before the start of the source: reads begin at a multiple of 2048. */
    void *writeCursor;  /**< +0x24 Place for the next read. */
    void *readCursor;   /**< +0x28 The last part, or the next one when @c partSize is 0. */
    int partSize;       /**< +0x2C Size of the last part, which the caller may still use. */
    void *fileHandle;   /**< +0x30 Handle of the FILIO layer; NULL without a file. */
    int filePosition;   /**< +0x34 Position of the next read in the file. */
    int fileSize;       /**< +0x38 Position where the data of the file ends. */
    char filename[200]; /**< +0x3C Path of the source that waits; empty: the file that is open. */
    int startOffset;    /**< +0x104 Start of the source that waits. */
    int pending;        /**< +0x108 A source waits to be opened. */
    /** +0x10C Called with kind 1 and the path when an open fails, where 0 asks for another try, and with kind 0 and
        NULL when a read gives less than asked, which ends the data. NULL after Open; the game sets none. */
    int(__cdecl *errorCallback)(int kind, char *filename);
};

/** @brief The functions of the service @c STREAMER=insane_streamer. */
struct streamer_vtable
{
    int(__cdecl *Open_51D6FD)(struct streamer_handle **handle, int bufferSize, int maxPartSize);
    void(__cdecl *Close_51D815)(struct streamer_handle **handlePtr);
    int(__cdecl *SetSource_51DB06)(struct streamer_handle *stream, char *path, int startOffset);
    int(__cdecl *IsReady_51DD1A)(struct streamer_handle *stream);
    void(__cdecl *FillBuffer_51D92B)(struct streamer_handle *stream, signed int maxBytes);
    int(__cdecl *GetChunk_51DD4F)(struct streamer_handle *stream, int size);
    void(__cdecl *Reset_51D8AF)(struct streamer_handle *stream);
    int(__cdecl *GetFillPercent_51DF9F)(struct streamer_handle *stream);
};

/**
 * @brief Registers the module and its service.
 * @param share The service table.
 * @param param Text that names the FILIO layer below, @c "FILIO=<name>"; not copied.
 * @return 0.
 */
int __cdecl streamer_InitStreamerModule_51D5F0(struct lec_share *share, void *param);

/**
 * @brief Removes the service and the module.
 * @return The result of the service table.
 */
int streamer_Shutdown_51D631(void);

/**
 * @brief Looks up the memory service and the FILIO layer.
 * @return 0, or -1 with a message when one is missing.
 */
int streamer_Startup_51D657(void);

/**
 * @brief Releases both services.
 * @return The result of the service table.
 */
int streamer_Cleanup_51D6D4(void);

/**
 * @brief Allocates a stream and its ring.
 * @param outHandle Receives the stream; not changed on an error. Free it with @ref streamer_Close_51D815.
 * @param bufferSize Size of the ring in bytes, at least 4096, rounded down to a multiple of 2048. A part of up to this
 *        size less 4095 always fits.
 * @param maxPartSize Largest part in bytes, at least 1.
 * @return 0, or -1 without memory or for sizes out of range, also when their sum is above @c INT_MAX.
 */
int __cdecl streamer_Open_51D6FD(struct streamer_handle **outHandle, int bufferSize, int maxPartSize);

/**
 * @brief Closes the file and frees the stream.
 * @param handlePtr The stream; set to NULL. With NULL, or for NULL, nothing happens.
 */
void __cdecl streamer_Close_51D815(struct streamer_handle **handlePtr);

/**
 * @brief Sets the file and the start of what comes next. The next FillBuffer opens it; until then the last source
 *        goes on.
 * @param stream The stream.
 * @param path Path of the file, 1 to 199 characters; copied. NULL: the file that is open.
 * @param startOffset Start in the file in bytes, not negative.
 * @return 0, or -1 when the file cannot be opened, there is none for a path of NULL, or an argument is out of range;
 *         the stream does not change then.
 */
int __cdecl streamer_SetSource_51DB06(struct streamer_handle *stream, char *path, int startOffset);

/**
 * @brief Empties the ring, closes the file and drops a source that waits, as after Open.
 * @param stream The stream.
 */
void __cdecl streamer_Reset_51D8AF(struct streamer_handle *stream);

/**
 * @brief Opens the source that waits, if any, and reads once from the file into the ring, as far as there is room.
 * @param stream The stream.
 * @param maxBytes Most bytes to read; 0 or less reads nothing. The call that opens a source reads up to the largest
 *        part instead.
 * @note The data ends where a read gives less than asked, or where the file ends. A source whose size or start the
 *       FILIO layer cannot reach has no data.
 */
void __cdecl streamer_FillBuffer_51D92B(struct streamer_handle *stream, signed int maxBytes);

/**
 * @brief Opens the source that waits. FillBuffer calls it.
 * @param stream The stream.
 * @return 0, -1 when no source waits, or -2 when the file cannot be opened: the last source goes on then.
 */
int __cdecl streamer_CheckPending_51DB85(struct streamer_handle *stream);

/**
 * @brief Tells whether a new source can begin.
 * @param stream The stream.
 * @return 1 from its first data until GetChunk begins it, also when it has none; else 0.
 */
int __cdecl streamer_IsReady_51DD1A(struct streamer_handle *stream);

/**
 * @brief Gives the next part of the source.
 * @param stream The stream.
 * @param size Size of the part in bytes, up to the largest part. A negative size gives no part: it only ends the use of
 *        the last one and drops what is left of a source when a new one was opened.
 * @return The address of the part, cast to @c int; valid until the next GetChunk, Reset or Close of the stream. 0: a
 *         new source begins with the next call. -1: the part is not there yet, or @p size is negative. -2: the part
 *         never comes, as the data has ended, no file is open and no source waits, @p size is above the largest part,
 *         or the ring is full without the whole part.
 */
int __cdecl streamer_GetChunk_51DD4F(struct streamer_handle *stream, int size);

/**
 * @brief Begins the new source: what is left of the last one is dropped. GetChunk calls it.
 * @param stream The stream.
 * @return 0, or -1 without a new source.
 */
int __cdecl streamer_ConsumeReady_51DEFF(struct streamer_handle *stream);

/**
 * @brief Tells whether the ring holds @p size bytes from @c readCursor on.
 * @param stream The stream.
 * @param size Number of bytes.
 * @return 1 or 0.
 */
int __cdecl streamer_HasData_51DF47(struct streamer_handle *stream, int size);

/**
 * @brief Tells how full the ring is.
 * @param stream The stream.
 * @return 0 to 100. 100 without a file, and when at most 2048 bytes of the file are left to read.
 */
int __cdecl streamer_GetFillPercent_51DF9F(struct streamer_handle *stream);

extern struct lec_module_vtable streamer_ModuleVtable_634250;
extern struct streamer_vtable streamer_StreamVtable_634260;

/* Set by Init and Startup. */
extern struct memory_buffers_vtable *streamer_MemoryService_6B8998;
extern struct lec_share *streamer_Share_6B899C;
extern struct insane_filio_vtable *streamer_FilioService_6B89A0;
extern void *streamer_Config_6B89A4;

#ifdef __cplusplus
}
#endif
