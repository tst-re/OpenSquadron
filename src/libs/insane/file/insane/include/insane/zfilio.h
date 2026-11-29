#pragma once

/**
 * @file zfilio.h
 * @brief INSANE ZFilio module -- transparent zlib decompression
 *        over a lower FILIO layer.
 *
 * Registers @c LECMODULE=insane_zfilio + @c FILIO=insane_zfilio
 * (no DEBUG service, unlike Cache / Bundle). On read-only opens
 * the module checks the file extension against the registered
 * compressed-extensions array (default: @c ".gz"; the game config
 * typically pushes @c ".znm" via @ref zfilio_Configure_51E061 cmd 1)
 * and, on match, opens the file with @ref zlib_OpenFile_5211E4. Non-matching
 * paths delegate straight through to the lower FILIO.
 *
 * Dependencies:
 *   - @c FILIO.chainto    (same alias as Cache / Bundle)
 *   - @c MEMORY.buffers   (same pool)
 *   - @c VIRTHERC.debug   (optional; only for "too many exts" /
 *                          "alloc fail" diagnostics)
 *
 * The binary's gzip stream layer (its own copy of zlib 1.0.9's gzio.c, with the
 * lower FILIO service wired in) is ported in insane/zlib_gz.h; the compression
 * core is the vendored lib/zlib-1.0.9. Vtable slot 6 is Flush, not GetSize (the
 * generic filio vtable names the slot GetSize): zfilio_Flush_51E665 never
 * returns a size.
 *
 * Namespace prefix: zfilio_ (including the Init entry -- 5.5 pre-
 *                   dated the end-of-milestone-5 harmonisation sweep
 *                   but is already aligned with the convention the
 *                   sweep later enforced on every other INSANE Init
 *                   entry: @c <module>_Init<Module>Module_<hexaddr>).
 * Original source file: zfilio.c
 */

#include <stddef.h>

#include "lecshare/types.h"
#include "insane/filio.h"
#include "insane/memory.h"
#include "insane/cache.h"   /* struct virtherc_vtable (forward) */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief 20-byte per-open handle.
 *
 * @c fileHandle is either a @c gz_stream (insane/zlib_gz.h; when @c isCompressed)
 * or a lower-FILIO handle. @c zlibPosition tracks the actual zlib
 * stream offset while @c logicalPosition tracks the caller's
 * requested offset -- seeks are lazy: @ref zfilio_Seek_51E5E1 only
 * updates @c logicalPosition and @ref zfilio_Read_51E460 calls
 * @c zlib_Seek_522148 when the two diverge.
 *
 * Original: zfilio_handle (typelib index 214).
 */
struct zfilio_handle {
    void *fileHandle;         /* +0x00  gz_stream OR chain handle */
    int   isCompressed;       /* +0x04 */
    int   uncompressedSize;   /* +0x08  read from .gz 4-byte footer at Open */
    int   zlibPosition;       /* +0x0C  real zlib stream offset */
    int   logicalPosition;    /* +0x10  caller-requested offset (lazy) */
};

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Module Init -- register @c LECMODULE=insane_zfilio and @c FILIO=insane_zfilio.
 * @return Always 0.
 */
int __cdecl zfilio_InitZFilioModule_51E020(struct lec_share *share, void *param);

/**
 * @brief Variadic config setter.
 * @param command First config ID. Zero terminates the list.
 * @details Only @p command @c 1 is supported: push a compressed-extension string onto @ref
 *          zfilio_CompressedExtensions_6344A0 (max 50 entries; slot 0 is reserved for the default @c
 *          ".gz"). Any other command returns @c -1.
 */
int __cdecl zfilio_Configure_51E061(int command, ...);

/**
 * @brief Unregister both services.
 */
int __cdecl zfilio_Shutdown_51E0F6(void);

/**
 * @brief Resolve @c FILIO.chainto + @c MEMORY.buffers + optional @c VIRTHERC.debug.
 * @return 0 on success, -1 if FILIO or MEMORY unavailable.
 */
int __cdecl zfilio_Startup_51E11C(void);

/**
 * @brief Release the cached service pointers.
 */
void __cdecl zfilio_Cleanup_51E1B5(void);

/**
 * @brief Open a file with optional zlib transparency.
 * @details Mode starts with 'r'/'R' and no '+' variant: if the path's extension (after the last '.')
 *          matches any registered compressed extension, the file is opened with @c zlib_OpenFile_5211E4
 *          and the 4-byte uncompressed-size footer is read. Non-matching paths and write modes delegate
 *          to the lower FILIO. Returns NULL on allocation / open failure.
 *
 * Original: zfilio.c
 */
struct zfilio_handle *__cdecl zfilio_Open_51E1FA(char *path, char *mode);

/**
 * @brief Close a handle: delegate to @c zlib_Close_5224A2 or the lower FILIO's Close, then free the
 *        20-byte block.
 *
 * Original: zfilio.c
 */
void __cdecl zfilio_Close_51E3F9(struct zfilio_handle *handle);

/**
 * @brief Read bytes.
 * @details Compressed path: applies any pending lazy seek (when @c zlibPosition != @c logicalPosition),
 *          reads via @c zlib_Read_521A4B, advances both positions. Uncompressed path: passthrough to
 *          lower FILIO.
 */
int __cdecl zfilio_Read_51E460(struct zfilio_handle *handle, void *buffer, int size);

/**
 * @brief Write bytes.
 * @details Compressed path: @c zlib_Write_521E08 + advance both positions. Uncompressed path:
 *          passthrough.
 */
int __cdecl zfilio_Write_51E515(struct zfilio_handle *handle, void *data, unsigned int size);

/**
 * @brief Tell.
 * @details Compressed: return tracked @c logicalPosition. Uncompressed: passthrough.
 */
int __cdecl zfilio_Tell_51E596(struct zfilio_handle *handle);

/**
 * @brief Seek.
 */
int __cdecl zfilio_Seek_51E5E1(struct zfilio_handle *handle, int offset, int origin);

/**
 * @brief Flush (vtable slot 6; the generic FILIO vtable names it GetSize).
 * @details Compressed: @c zlib_Flush_521FB7(fileHandle, 4), a gzflush with Z_FINISH that returns 0 or a
 *          zlib error code (never a size). Uncompressed: slot 6 of the lower layer. A handle without a
 *          file handle returns the handle pointer.
 */
int __cdecl zfilio_Flush_51E665(struct zfilio_handle *handle);

/* ------------------------------------------------------------------ */
/*  Module vtables + state globals                                     */
/* ------------------------------------------------------------------ */

extern struct lec_module_vtable         zfilio_ModuleVtable_634570;
extern struct insane_filio_vtable       zfilio_FilioVtable_634580;

extern struct memory_buffers_vtable    *zfilio_MemoryService_6B89AC;
extern struct lec_share                *zfilio_Share_6B89B0;
extern struct virtherc_vtable    *zfilio_DebugService_6B89B4;
extern void                            *zfilio_Config_6B89B8;

/**
 * @brief Lower FILIO service -- note the unusual address at
 *        @c 0x708690, separated from the other @c 6B89XX module
 *        globals. The binary shares this symbol with its internal
 *        gzip stream layer (insane_zlib.c reads the same service pointer).
 *
 * Original: zfilio_FilioService (zfilio.c @ 0x708690)
 */
extern struct insane_filio_vtable      *zfilio_FilioService_708690;

extern int                              zfilio_ExtensionCount_634498;
extern char                            *zfilio_CompressedExtensions_6344A0[50];
extern int                              zfilio_DebugFlags_634568;

#ifdef __cplusplus
}
#endif
