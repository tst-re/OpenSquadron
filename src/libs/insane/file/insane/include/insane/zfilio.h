#pragma once

/**
 * @file zfilio.h
 * @brief ZFilio layer of FILIO: unpacks gzip files while they are read.
 *
 * A file opened for reading whose path ends with a registered extension is unpacked (docs/formats/znm.md). The
 * extension .gz is always registered; the game adds .znm. A file with such an extension that is not packed, and every
 * other open, goes to the next layer, and the handle passes all calls on to it. An empty file with such an extension
 * counts as packed.
 * The data of the PC version has no packed file. N64, or another INSANE game?
 *
 * Services it uses: @c FILIO.chainto (the next layer), @c MEMORY.buffers and, if there is one, @c VIRTHERC.debug.
 * Services it registers: @c LECMODULE=insane_zfilio and @c FILIO=insane_zfilio.
 */

#include <stddef.h>

#include "lecshare/types.h"
#include "insane/filio.h"
#include "insane/memory.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** Number of extensions that can be registered, with .gz. */
#define ZFILIO_MAX_EXTENSIONS 50

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

struct virtherc_vtable;

/** An open file: a gzip stream or a handle of the next layer. The last three fields are for a gzip stream only. */
struct zfilio_handle
{
    void *fileHandle;     /**< +0x00, gz_stream (zlib_gz.h) or handle of the next layer */
    int isCompressed;     /**< +0x04, not 0: fileHandle is a gz_stream */
    int uncompressedSize; /**< +0x08, size of the unpacked data, from the last 4 bytes of the file */
    int zlibPosition;     /**< +0x0C, position of the gzip stream in the unpacked data */
    int logicalPosition;  /**< +0x10, position of the caller; the next read moves the stream there */
};

/* ------------------------------------------------------------------ */
/*  Module                                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Registers the services of ZFilio.
 * @param share Service table.
 * @param param Configuration of the module, passed to every service lookup.
 * @return 0.
 */
int __cdecl zfilio_InitZFilioModule_51E020(struct lec_share *share, void *param);

/**
 * @brief Registers extensions of packed files, from pairs of a command and a value that end with the command 0.
 * @param command First command: 1 = add an extension. Its value is the text with the dot, which has to stay valid.
 * @return 0, or -1 for an unknown command; the pairs before it count.
 * @details The list keeps its content when the module stops. In a full list an extension is left out, with a
 *          message when there is a debug service.
 */
int __cdecl zfilio_Configure_51E061(int command, ...);

/**
 * @brief Unregisters the services.
 * @return Result of the last call to the service table. No caller uses it.
 */
int __cdecl zfilio_Shutdown_51E0F6(void);

/**
 * @brief Looks up the services ZFilio uses.
 * @return 0, or -1 without the next layer or the memory service.
 */
int __cdecl zfilio_Startup_51E11C(void);

/** @brief Releases the services. */
void __cdecl zfilio_Cleanup_51E1B5(void);

/* ------------------------------------------------------------------ */
/*  Functions of the layer                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Opens a file, as a gzip stream when it is packed.
 * @param path Path of the file. The text from its last dot on is compared with the extensions, without case.
 * @param mode Mode of fopen.
 * @return The handle, or NULL when the next layer cannot open the file or memory is missing.
 * @details A packed file is opened a second time to read its size.
 */
struct zfilio_handle *__cdecl zfilio_Open_51E1FA(char *path, char *mode);

/**
 * @brief Closes a file.
 * @param handle The handle.
 */
void __cdecl zfilio_Close_51E3F9(struct zfilio_handle *handle);

/**
 * @brief Reads from the position on.
 * @param handle The handle.
 * @param buffer Receives the data.
 * @param size Bytes to read; 0 or less reads nothing.
 * @return Bytes read.
 * @details A read at a position before that of the gzip stream unpacks the file from its start again.
 */
int __cdecl zfilio_Read_51E460(struct zfilio_handle *handle, void *buffer, int size);

/**
 * @brief Writes to a file that is not packed.
 * @param handle The handle.
 * @param data The bytes to write.
 * @param size Their number.
 * @return Bytes written.
 */
int __cdecl zfilio_Write_51E515(struct zfilio_handle *handle, void *data, unsigned int size);

/**
 * @brief Gives the position.
 * @param handle The handle.
 * @return Position in the unpacked data.
 */
int __cdecl zfilio_Tell_51E596(struct zfilio_handle *handle);

/**
 * @brief Moves the position. In a packed file nothing is read before the next read.
 * @param handle The handle.
 * @param offset Offset from @p origin.
 * @param origin 0 = start, 1 = position, 2 = end; any other value leaves the position of a packed file.
 * @return Result of the next layer for a file that is not packed.
 */
int __cdecl zfilio_Seek_51E5E1(struct zfilio_handle *handle, int offset, int origin);

/**
 * @brief Writes buffered data of a file that is not packed.
 * @param handle The handle.
 * @return Result of the next layer.
 */
int __cdecl zfilio_Flush_51E665(struct zfilio_handle *handle);

/* ------------------------------------------------------------------ */
/*  State                                                              */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable zfilio_ModuleVtable_634570;
extern struct insane_filio_vtable zfilio_FilioVtable_634580;

extern struct memory_buffers_vtable *zfilio_MemoryService_6B89AC;
extern struct lec_share *zfilio_Share_6B89B0;
extern struct virtherc_vtable *zfilio_DebugService_6B89B4;
extern void *zfilio_Config_6B89B8;

/** The next layer. The gzip reader (insane_zlib.c) uses it too. */
extern struct insane_filio_vtable *zfilio_FilioService_708690;

/** Number of registered extensions. */
extern int zfilio_ExtensionCount_634498;

/** The registered extensions. */
extern char *zfilio_CompressedExtensions_6344A0[ZFILIO_MAX_EXTENSIONS];

/** Bit 0: a message when there is no memory for a handle. */
extern int zfilio_DebugFlags_634568;

#ifdef __cplusplus
}
#endif
