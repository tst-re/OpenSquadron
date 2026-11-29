#pragma once

/**
 * @file readauto.h
 * @brief READAUTO -- the auto-detecting image reader. Publisher of the
 *        @c READANIM=insane_auto service (@ref readauto_ReadAnimVtable_637910,
 *        bound into @ref insane_ReadAnim_708624) and of the
 *        @c LECMODULE=insane_readauto lifecycle module.
 *
 * READAUTO decodes nothing itself. It is a meta-reader: for a given file it
 * walks every module registered under the @c READANIM service type (the
 * format readers ilbm, flic, pcx, gif, bm, tga and jpeg, in registration
 * order), skips its own vtable, and probes each reader's CanRead in two
 * passes (pass 0 = file name extension, pass 1 = file contents). The first
 * reader whose CanRead claims the file is opened and bound into an 8-byte
 * wrapper; GetFrameInfo, GetFrame and Close are forwarded to that reader's
 * matching slot.
 *
 * Every reader, including READAUTO, publishes the shared
 * @ref insane_readanim_vtable shape (insane/services.h).
 *
 * Namespace prefix: readauto_
 * Original source file: Readauto.c (F:\btm\INSANE\source\image\Readauto.c)
 */

#include <stddef.h>           /* offsetof */

#include "lecshare/types.h"   /* struct lec_share, struct lec_module_vtable */
#include "insane/memory.h"    /* struct memory_buffers_vtable */
#include "insane/stdfile.h"   /* struct stdfile_file_vtable */
#include "insane/services.h"  /* struct insane_readanim_vtable, hal_color_rgba */

#ifdef __cplusplus
extern "C" {
#endif

struct insane_bitmap;

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief 8-byte handle returned by @ref readauto_Open_53CC53.
 *
 * Holds the bound format reader's vtable and that reader's own handle.
 * Every stream operation is forwarded to @c reader with @c subHandle.
 *
 * Original: readauto_wrapper (Readauto.c).
 */
struct readauto_wrapper {
    struct insane_readanim_vtable *reader;    /**< +0x00 Bound format reader. */
    void                          *subHandle; /**< +0x04 Format reader handle. */
};
_Static_assert(sizeof(struct readauto_wrapper) == 8, "readauto_wrapper must be 8 bytes");
_Static_assert(offsetof(struct readauto_wrapper, reader) == 0x00, "readauto_wrapper.reader @ 0x00");
_Static_assert(offsetof(struct readauto_wrapper, subHandle) == 0x04, "readauto_wrapper.subHandle @ 0x04");

/* ------------------------------------------------------------------ */
/*  Module vtables + service pointers (defined in readauto.c).         */
/* ------------------------------------------------------------------ */

/**
 * @brief Module lifecycle vtable registered under
 *        @c LECMODULE=insane_readauto.
 *
 * Original: readauto_ModuleVtable (Readauto.c @ 0x637900).
 */
extern struct lec_module_vtable readauto_ModuleVtable_637900;

/**
 * @brief READANIM service vtable registered under @c READANIM=insane_auto
 *        (bound into @ref insane_ReadAnim_708624).
 *
 * Original: readauto_ReadAnimVtable (Readauto.c @ 0x637910).
 */
extern struct insane_readanim_vtable readauto_ReadAnimVtable_637910;

/** @brief MEMORY.workspace service, acquired at Startup. Original: 0x6C5C00. */
extern struct memory_buffers_vtable *readauto_MemoryService_6C5C00;
/** @brief FILE.io service, acquired at Startup. Original: 0x6C5C04. */
extern struct stdfile_file_vtable   *readauto_FileService_6C5C04;
/** @brief LecShare API, cached at Init. Original: 0x6C5C08. */
extern struct lec_share             *readauto_Share_6C5C08;
/** @brief Module parameter, cached at Init. Original: 0x6C5C0C. */
extern void                         *readauto_Config_6C5C0C;

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Module init: publishes the LECMODULE and READANIM services.
 * @param share LecShare API.
 * @param param Module parameter.
 * @return Always 0.
 * @details Stores the LecShare API and the parameter, registers @c LECMODULE=insane_readauto
 *          (lifecycle) and @c READANIM=insane_auto.
 */
int __cdecl readauto_Init_53C9A0(struct lec_share *share, void *param);

/**
 * @brief Module shutdown: unregisters READANIM and LECMODULE.
 * @return Result of the last UnregisterService call (callers ignore it).
 */
int __cdecl readauto_Shutdown_53C9E1(void);

/**
 * @brief Module startup: acquires the MEMORY.workspace and FILE.io services.
 * @return 0 on success, -1 if either service is missing (a message is logged).
 */
int __cdecl readauto_Startup_53CA07(void);

/**
 * @brief Module cleanup: releases the MEMORY and FILE services.
 */
void __cdecl readauto_Cleanup_53CA84(void);

/**
 * @brief READANIM slot 0 (GetInfo): module strings and the extension list of every other reader.
 * @param query Info query index.
 * @return Info string, or an empty string (query out of range or past the last extension).
 * @details Query 0 = name, 1 = short description, 2 = long description. Queries 100..119 enumerate the
 *          file extensions of every other READANIM reader: for each registered READANIM service (the
 *          own vtable is skipped) the reader's GetInfo(100), GetInfo(101), ... is called until it
 *          returns NULL or an empty string; every non-empty string consumes one query step, and the
 *          string that brings the query below 100 is returned.
 */
char *__cdecl readauto_GetInfo_53CAAD(int query);

/**
 * @brief READANIM slot 6 (CanRead): never claims a file.
 * @return Always 0.
 * @details Takes no arguments; the vtable call passes (filename, pass), which are left on the stack
 *          unread.
 */
int __cdecl readauto_CanRead_53CBFE(void);

/**
 * @brief READANIM slot 5 (OpenAndGetFrame): Open + GetFrame + Close.
 * @param bitmap Receives the decoded frame.
 * @param palette Receives the 256-entry palette.
 * @param filename File to read.
 * @return 0 on success, otherwise the Open or GetFrame error code.
 * @details Opens the file through @ref readauto_Open_53CC53, decodes the first frame into @p bitmap and
 *          @p palette, then closes the handle. Close is skipped when Open fails.
 */
int __cdecl readauto_OpenAndGetFrame_53CC05(struct insane_bitmap *bitmap, hal_color_rgba *palette,
                                            char *filename);

/**
 * @brief READANIM slot 1 (Open): opens a file with the first reader that claims it.
 * @param outHandle Receives the wrapper on success (left unchanged otherwise).
 * @param filename File to open.
 * @return 0 on success, -1 if no reader matches or the wrapper allocation fails, otherwise the reader's
 *         Open error.
 *
 * Original: Readauto.c
 */
int __cdecl readauto_Open_53CC53(struct readauto_wrapper **outHandle, char *filename);

/**
 * @brief READANIM slot 2 (Close): closes the bound reader and frees the wrapper.
 * @param handlePtr Address of the wrapper pointer; set to NULL.
 * @details Calls the reader's Close on the sub-handle, releases the reader service, frees the wrapper
 *          (Readauto.c line 310) and clears @p *handlePtr. @p *handlePtr is dereferenced without a NULL
 *          check.
 *
 * Original: Readauto.c
 */
void __cdecl readauto_Close_53CE03(struct readauto_wrapper **handlePtr);

/**
 * @brief READANIM slot 3 (GetFrameInfo): forwards to the bound reader.
 * @param wrapper Wrapper from @ref readauto_Open_53CC53.
 * @param outWidth Receives the width.
 * @param outHeight Receives the height.
 * @param outDuration Receives the frame duration.
 * @param outFormat Receives the pixel format.
 * @param outFrameCount Receives the frame count.
 * @return The reader's result.
 * @details Calls the reader's GetFrameInfo with the sub-handle and the five output pointers unchanged.
 */
int __cdecl readauto_GetFrameInfo_53CE64(struct readauto_wrapper *wrapper, int *outWidth, int *outHeight,
                                         int *outDuration, int *outFormat, int *outFrameCount);

/**
 * @brief READANIM slot 4 (GetFrame): forwards to the bound reader.
 * @param wrapper Wrapper from @ref readauto_Open_53CC53.
 * @param bitmap Receives the decoded frame.
 * @param palette Receives the 256-entry palette.
 * @return The reader's result.
 * @details Calls the reader's GetFrame(subHandle, bitmap, palette).
 *
 * Original: Readauto.c
 */
int __cdecl readauto_GetFrame_53CE98(struct readauto_wrapper *wrapper, struct insane_bitmap *bitmap,
                                     hal_color_rgba *palette);

#ifdef __cplusplus
}
#endif
