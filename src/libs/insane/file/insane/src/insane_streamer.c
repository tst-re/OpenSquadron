/**
 * @file insane_streamer.c
 * @brief The streamer: reads a file through FILIO into a ring buffer and gives it out in parts (see streamer.h).
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "insane/streamer.h"
#include "internal/insane_streamer_internal.h"

/* The first read of a source starts at a multiple of this size. The ring keeps up to so many bytes free. It is never
   filled completely, so that a full ring is not taken for an empty one. */
#define STREAMER_SECTOR_SIZE 2048

/* lecshare removes spaces from the names of services in place, so they are arrays. */
static char LECMODULE_INSANE_STREAMER[] = "LECMODULE=insane_streamer";
static char STREAMER_INSANE_STREAMER[] = "STREAMER=insane_streamer";
static char MEMORY_WORKSPACE[] = "MEMORY.workspace";
static char FILIO_IO[] = "FILIO.io";
static char RB_MODE[] = "rb";

/* The name and the lines the memory service gets with each request. */
static const char CDSTREAM_C[] = "D:\\Scoundrel\\Libs\\insane\\source\\FILE\\Cdstream.c";

struct memory_buffers_vtable *streamer_MemoryService_6B8998;
struct lec_share *streamer_Share_6B899C;
struct insane_filio_vtable *streamer_FilioService_6B89A0;
void *streamer_Config_6B89A4;
int streamer_BufferLock_6B89A8;

struct lec_module_vtable streamer_ModuleVtable_634250 = {
    &streamer_InitStreamerModule_51D5F0,
    &streamer_Shutdown_51D631,
    &streamer_Startup_51D657,
    (void(__cdecl *)(void)) & streamer_Cleanup_51D6D4,
};

struct streamer_vtable streamer_StreamVtable_634260 = {
    &streamer_Open_51D6FD,       &streamer_Close_51D815,    &streamer_SetSource_51DB06, &streamer_IsReady_51DD1A,
    &streamer_FillBuffer_51D92B, &streamer_GetChunk_51DD4F, &streamer_Reset_51D8AF,     &streamer_GetFillPercent_51DF9F,
};

/* Module */

int __cdecl streamer_InitStreamerModule_51D5F0(struct lec_share *share, void *param)
{
    streamer_Share_6B899C = share;
    streamer_Config_6B89A4 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_STREAMER, &streamer_ModuleVtable_634250);
    streamer_Share_6B899C->RegisterService_50BB16(STREAMER_INSANE_STREAMER, &streamer_StreamVtable_634260);

    return 0;
}

int streamer_Shutdown_51D631(void)
{
    streamer_Share_6B899C->UnregisterService_50BBDE(STREAMER_INSANE_STREAMER);

    return streamer_Share_6B899C->UnregisterService_50BBDE(LECMODULE_INSANE_STREAMER);
}

int streamer_Startup_51D657(void)
{
    streamer_MemoryService_6B8998 = (struct memory_buffers_vtable *)streamer_Share_6B899C->GetService_50BC78(
        MEMORY_WORKSPACE, streamer_Config_6B89A4);
    streamer_FilioService_6B89A0 =
        (struct insane_filio_vtable *)streamer_Share_6B899C->GetService_50BC78(FILIO_IO, streamer_Config_6B89A4);

    if (streamer_MemoryService_6B8998 == NULL)
    {
        streamer_Share_6B899C->Printf_50C66C("Streamer Module: Cannot allocate memory services.");
        return -1;
    }

    if (streamer_FilioService_6B89A0 == NULL)
    {
        streamer_Share_6B899C->Printf_50C66C("Streamer Module: Cannot allocate filio services.");
        return -1;
    }

    return 0;
}

int streamer_Cleanup_51D6D4(void)
{
    streamer_Share_6B899C->ReleaseService_50BDBD(streamer_MemoryService_6B8998);

    return streamer_Share_6B899C->ReleaseService_50BDBD(streamer_FilioService_6B89A0);
}

/* Open, Close and Reset */

int __cdecl streamer_Open_51D6FD(struct streamer_handle **outHandle, int bufferSize, int maxPartSize)
{
    struct streamer_handle *handle;

    handle = (struct streamer_handle *)streamer_MemoryService_6B8998->Alloc_55032D(sizeof(*handle), CDSTREAM_C, 195);

    if (handle == NULL)
    {
        return -1;
    }

    handle->errorCallback = NULL;
    handle->dataBuffer = streamer_MemoryService_6B8998->Alloc_55032D(maxPartSize + bufferSize, CDSTREAM_C, 199);

    if (handle->dataBuffer == NULL)
    {
        streamer_MemoryService_6B8998->Free_550477(handle, CDSTREAM_C, 214);
        return -1;
    }

    handle->ringSize = bufferSize & ~(STREAMER_SECTOR_SIZE - 1);
    handle->maxPartSize = maxPartSize;
    handle->ringEnd = (char *)handle->dataBuffer + handle->ringSize;
    handle->fileHandle = NULL;
    handle->startOffset = 0;
    handle->pending = 0;
    memset(handle->dataBuffer, 0, (size_t)handle->ringSize);
    *outHandle = handle;

    return 0;
}

static void streamer_CloseFile(struct streamer_handle *stream)
{
    if (stream->fileHandle != NULL)
    {
        streamer_FilioService_6B89A0->Close(stream->fileHandle);
        stream->fileHandle = NULL;
    }
}

void __cdecl streamer_Close_51D815(struct streamer_handle **handlePtr)
{
    struct streamer_handle *handle;

    if (handlePtr == NULL)
    {
        return;
    }

    handle = *handlePtr;
    streamer_CloseFile(handle);

    if (handle->dataBuffer != NULL)
    {
        streamer_MemoryService_6B8998->Free_550477(handle->dataBuffer, CDSTREAM_C, 239);
    }

    streamer_MemoryService_6B8998->Free_550477(handle, CDSTREAM_C, 240);
    *handlePtr = NULL;
}

void __cdecl streamer_Reset_51D8AF(struct streamer_handle *stream)
{
    stream->newSource = 0;
    stream->ready = 0;
    stream->writeCursor = stream->dataBuffer;
    stream->readCursor = stream->dataBuffer;
    stream->partSize = 0;
    stream->skipBytes = 0;
    streamer_CloseFile(stream);
    stream->lockCount = 0;
}

/* Source */

int __cdecl streamer_SetSource_51DB06(struct streamer_handle *stream, char *path, int startOffset)
{
    void *probe;

    if (path != NULL)
    {
        probe = streamer_FilioService_6B89A0->Open(path, RB_MODE);

        if (probe == NULL)
        {
            return -1;
        }

        streamer_FilioService_6B89A0->Close(probe);
        strcpy(stream->filename, path);
    }
    else
    {
        stream->filename[0] = 0;
    }

    stream->startOffset = startOffset;
    stream->pending = 1;

    return 0;
}

/* Opens the file of the source, and tries again as long as errorCallback asks for it. */
static void *streamer_OpenSource(struct streamer_handle *stream)
{
    void *file;

    do
    {
        file = streamer_FilioService_6B89A0->Open(stream->filename, RB_MODE);
    } while (file == NULL && stream->errorCallback != NULL && stream->errorCallback(1, stream->filename) == 0);

    return file;
}

int __cdecl streamer_CheckPending_51DB85(struct streamer_handle *stream)
{
    int sectorOffset = stream->startOffset & ~(STREAMER_SECTOR_SIZE - 1);
    void *file;

    if (!stream->pending)
    {
        return -1;
    }

    if (stream->filename[0] != 0)
    {
        file = streamer_OpenSource(stream);

        if (file == NULL)
        {
            stream->pending = 0;
            return -2;
        }

        streamer_CloseFile(stream);
        stream->fileHandle = file;
        streamer_FilioService_6B89A0->Seek(file, 0, SEEK_END);
        stream->fileSize = streamer_FilioService_6B89A0->Tell(file);
    }

    streamer_FilioService_6B89A0->Seek(stream->fileHandle, sectorOffset, SEEK_SET);
    stream->filePosition = sectorOffset;
    ++stream->lockCount;
    stream->sourceCursor = stream->writeCursor;
    stream->skipBytes = stream->startOffset - sectorOffset;
    stream->newSource = 1;
    stream->ready = 0;
    --stream->lockCount;
    stream->pending = 0;

    return 0;
}

/* Ring */

/* The bytes a read can put at writeCursor; 0 when the ring is full. */
static int streamer_GetFreeSpace(const struct streamer_handle *stream)
{
    int spaceToEnd = (int)((char *)stream->ringEnd - (char *)stream->writeCursor);
    int space;

    if (stream->readCursor == stream->dataBuffer)
    {
        if (spaceToEnd > STREAMER_SECTOR_SIZE)
        {
            return spaceToEnd - STREAMER_SECTOR_SIZE;
        }
    }
    else if ((char *)stream->readCursor <= (char *)stream->writeCursor)
    {
        return spaceToEnd;
    }

    space = (int)((char *)stream->readCursor - (char *)stream->writeCursor) - STREAMER_SECTOR_SIZE;

    return space < STREAMER_SECTOR_SIZE ? 0 : space & ~(STREAMER_SECTOR_SIZE - 1);
}

static void streamer_AdvanceWriteCursor(struct streamer_handle *stream, int size)
{
    char *newWrite = (char *)stream->writeCursor + size;

    if (newWrite >= (char *)stream->ringEnd)
    {
        newWrite -= stream->ringSize;
    }

    stream->writeCursor = newWrite;
}

void __cdecl streamer_FillBuffer_51D92B(struct streamer_handle *stream, signed int maxBytes)
{
    int limit = streamer_CheckPending_51DB85(stream) == 0 ? stream->maxPartSize : maxBytes;
    int space;
    int readLen;

    if (stream->fileHandle == NULL || stream->filePosition >= stream->fileSize)
    {
        return;
    }

    space = streamer_GetFreeSpace(stream);

    if (space == 0)
    {
        return;
    }

    space = space < limit ? space : limit;
    readLen = stream->fileSize - stream->filePosition;
    readLen = readLen < space ? readLen : space;

    if (streamer_FilioService_6B89A0->Read(stream->fileHandle, stream->writeCursor, readLen) != readLen)
    {
        streamer_FilioService_6B89A0->Seek(stream->fileHandle, stream->filePosition, SEEK_SET);

        if (stream->errorCallback != NULL)
        {
            stream->errorCallback(0, NULL);
        }

        return;
    }

    /* By the space, not by the bytes read: they differ at the end of the file. */
    stream->filePosition += space;
    streamer_AdvanceWriteCursor(stream, space);

    if (stream->newSource)
    {
        stream->ready = 1;
    }
}

/* Parts */

int __cdecl streamer_IsReady_51DD1A(struct streamer_handle *stream)
{
    return stream->ready && stream->newSource;
}

int __cdecl streamer_ConsumeReady_51DEFF(struct streamer_handle *stream)
{
    if (!stream->newSource)
    {
        return -1;
    }

    stream->newSource = 0;
    stream->ready = 0;
    stream->readCursor = stream->sourceCursor;
    stream->partSize = 0;

    return 0;
}

/* The bytes from readCursor to writeCursor. */
static int streamer_GetAvailable(const struct streamer_handle *stream)
{
    int available = (int)((char *)stream->writeCursor - (char *)stream->readCursor);

    return available < 0 ? available + stream->ringSize : available;
}

int __cdecl streamer_HasData_51DF47(struct streamer_handle *stream, int size)
{
    return streamer_GetAvailable(stream) >= size;
}

static void streamer_AdvanceReadCursor(struct streamer_handle *stream, int size)
{
    char *newRead = (char *)stream->readCursor + size;

    if (newRead >= (char *)stream->ringEnd)
    {
        newRead -= stream->ringSize;
    }

    stream->readCursor = newRead;
}

/* Makes the part at readCursor continuous: what lies at the start of the ring is copied behind its end. */
static void streamer_JoinPart(struct streamer_handle *stream)
{
    int overshoot = (int)((char *)stream->readCursor + stream->partSize - (char *)stream->ringEnd);

    if (overshoot > 0)
    {
        memcpy(stream->ringEnd, stream->dataBuffer, (size_t)overshoot);
    }
}

int __cdecl streamer_GetChunk_51DD4F(struct streamer_handle *stream, int size)
{
    char *part;

    if (stream->lockCount || stream->fileHandle == NULL)
    {
        return -1;
    }

    if (size > stream->maxPartSize)
    {
        streamer_Share_6B899C->Printf_50C66C("File Streamer:  Invalid frame size %ld", size);
        return -2;
    }

    /* The last part is no longer used. */
    if (!streamer_BufferLock_6B89A8)
    {
        streamer_AdvanceReadCursor(stream, stream->partSize);
        stream->partSize = 0;
        streamer_BufferLock_6B89A8 = 1;
    }

    if (size < 0)
    {
        if (stream->newSource)
        {
            stream->readCursor = stream->sourceCursor;
        }

        streamer_BufferLock_6B89A8 = 0;
        return -1;
    }

    if (stream->newSource)
    {
        streamer_ConsumeReady_51DEFF(stream);
        streamer_BufferLock_6B89A8 = 0;
        return 0;
    }

    /* The first part of a source includes the bytes before its start. */
    size += stream->skipBytes;

    if (!streamer_HasData_51DF47(stream, size))
    {
        return -1;
    }

    streamer_BufferLock_6B89A8 = 0;
    stream->partSize = size;
    streamer_JoinPart(stream);
    part = (char *)stream->readCursor + stream->skipBytes;
    stream->skipBytes = 0;

    return (int)(intptr_t)part;
}

int __cdecl streamer_GetFillPercent_51DF9F(struct streamer_handle *stream)
{
    if (stream->fileHandle == NULL || stream->filePosition >= stream->fileSize - STREAMER_SECTOR_SIZE)
    {
        return 100;
    }

    return 100 * streamer_GetAvailable(stream) / stream->ringSize;
}
