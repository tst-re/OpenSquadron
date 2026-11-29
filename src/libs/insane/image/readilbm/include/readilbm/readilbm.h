#pragma once

/**
 * @file readilbm.h
 * @brief READILBM -- the Electronic Arts IFF ILBM / PBM (.LBM) READANIM sub-reader.
 *
 * One of the format-specific readers that READAUTO auto-detects. @c Init
 * registers the @c LECMODULE=insane_readilbm lifecycle module plus the
 * @c READANIM=insane_ilbm service-type entry (@ref readilbm_ReadanimVtable_637538).
 * That second registration is the chain hook: READAUTO's
 * @c GetObjectsOfTypeCount("READANIM") enumerates every @c READANIM object and
 * resolves each one's vtable through @c GetService("READANIM.chainto", ...),
 * so once READILBM has published @c READANIM=insane_ilbm, READAUTO can probe its
 * @c CanRead, call its @c Open and forward frame ops to it.
 *
 * READILBM decodes 8-bit Electronic Arts (Deluxe Paint) IFF images in either
 * the Amiga interleaved-bitplane @c ILBM form or the PC chunky @c PBM form.
 * The IFF container is big-endian: the 4CC chunk tags, the 32-bit chunk sizes
 * and the BMHD 16-bit fields are stored most-significant byte first. Both BODY
 * variants support ByteRun1 (PackBits) RLE and an uncompressed encoding. The
 * CMAP chunk is expanded into a 256-entry @c hal_color_rgba palette.
 * Multi-frame animations are numerically sequenced still files discovered
 * through @ref img_CountSequencedFiles_53CEC0 / @ref img_NextSequencedName_53CF6F.
 *
 * The published vtable is the shared 7-slot @c insane_readanim_vtable.
 *
 * Namespace prefix: readilbm_
 * Original source file: Readilbm.c (F:\\btm\\INSANE\\source\\image\\Readilbm.c)
 */

#include <stddef.h>           /* offsetof */
#include <stdint.h>           /* uint8_t, int16_t */

#include "lecshare/types.h"   /* struct lec_share, struct lec_module_vtable */
#include "insane/memory.h"    /* struct memory_buffers_vtable */
#include "insane/stdfile.h"   /* struct stdfile_file_vtable */
#include "insane/bitmap.h"    /* struct insane_bitmap */
#include "insane/services.h"  /* struct insane_readanim_vtable, struct hal_color_rgba */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

#pragma pack(push, 1)
/**
 * @brief 20-byte IFF BMHD (bitmap header) chunk body.
 *
 * Read in one block by @ref readilbm_ParseBMHD_53C8B7, which byte-swaps the
 * 16-bit fields to host order; the byte fields are kept as read.
 *
 * Original: ilbm_bmhd (Readilbm.c).
 */
struct ilbm_bmhd {
    int16_t w;                /**< +0x00 Image width in pixels. */
    int16_t h;                /**< +0x02 Image height in pixels. */
    int16_t x;                /**< +0x04 Position x. */
    int16_t y;                /**< +0x06 Position y. */
    uint8_t nPlanes;          /**< +0x08 Number of bitplanes. */
    uint8_t masking;          /**< +0x09 Masking technique (ignored by the reader). */
    uint8_t compression;      /**< +0x0A 0 = none, 1 = ByteRun1. */
    uint8_t pad1;             /**< +0x0B */
    int16_t transparentColor; /**< +0x0C Transparent colour index. */
    uint8_t xAspect;          /**< +0x0E */
    uint8_t yAspect;          /**< +0x0F */
    int16_t pageWidth;        /**< +0x10 Source page width. */
    int16_t pageHeight;       /**< +0x12 Source page height. */
};
#pragma pack(pop)

/**
 * @brief 8-byte IFF chunk header (host order after the big-endian read).
 *
 * Original: iff_chunk_header (Readilbm.c).
 */
struct iff_chunk_header {
    int tag;                  /**< +0x00 4CC tag, first character in the high byte. */
    int size;                 /**< +0x04 Data size in bytes (pad byte excluded). */
};

/**
 * @brief 448-byte (0x1C0) IFF ILBM/PBM reader handle returned by
 *        @ref readilbm_Open_53BD92.
 *
 * Original: readilbm_handle (Readilbm.c).
 */
struct readilbm_handle {
    int                     unknown_00;        /**< +0x000 Never accessed by the reader. */
    struct ilbm_bmhd        bmhd;              /**< +0x004 Parsed BMHD. */
    struct iff_chunk_header chunk;             /**< +0x018 Current chunk header. */
    void                   *fileHandle;        /**< +0x020 Open FILE.io stream. */
    int                     iffType;           /**< +0x024 FORM type 4CC ('ILBM' / 'PBM '). */
    int                     frameIndex;        /**< +0x028 Number of GetFrame calls so far. */
    int                     totalFrames;       /**< +0x02C Sequenced-file count. */
    char                    filename[200];     /**< +0x030 Current sequence member path. */
    char                    nextFilename[200]; /**< +0x0F8 Next sequenced name. */
};

_Static_assert(sizeof(struct ilbm_bmhd) == 20, "ilbm_bmhd must be 20 bytes");
_Static_assert(offsetof(struct ilbm_bmhd, nPlanes) == 0x08, "ilbm_bmhd.nPlanes offset");
_Static_assert(offsetof(struct ilbm_bmhd, compression) == 0x0A, "ilbm_bmhd.compression offset");
_Static_assert(offsetof(struct ilbm_bmhd, transparentColor) == 0x0C, "ilbm_bmhd.transparentColor offset");
_Static_assert(offsetof(struct ilbm_bmhd, pageWidth) == 0x10, "ilbm_bmhd.pageWidth offset");
_Static_assert(offsetof(struct ilbm_bmhd, pageHeight) == 0x12, "ilbm_bmhd.pageHeight offset");
_Static_assert(sizeof(struct iff_chunk_header) == 8, "iff_chunk_header must be 8 bytes");
_Static_assert(offsetof(struct iff_chunk_header, size) == 0x04, "iff_chunk_header.size offset");
_Static_assert(sizeof(struct readilbm_handle) == 448, "readilbm_handle must be 448 bytes");
_Static_assert(offsetof(struct readilbm_handle, bmhd) == 0x04, "readilbm_handle.bmhd offset");
_Static_assert(offsetof(struct readilbm_handle, chunk) == 0x18, "readilbm_handle.chunk offset");
_Static_assert(offsetof(struct readilbm_handle, fileHandle) == 0x20, "readilbm_handle.fileHandle offset");
_Static_assert(offsetof(struct readilbm_handle, iffType) == 0x24, "readilbm_handle.iffType offset");
_Static_assert(offsetof(struct readilbm_handle, frameIndex) == 0x28, "readilbm_handle.frameIndex offset");
_Static_assert(offsetof(struct readilbm_handle, totalFrames) == 0x2C, "readilbm_handle.totalFrames offset");
_Static_assert(offsetof(struct readilbm_handle, filename) == 0x30, "readilbm_handle.filename offset");
_Static_assert(offsetof(struct readilbm_handle, nextFilename) == 0xF8, "readilbm_handle.nextFilename offset");

/* ------------------------------------------------------------------ */
/*  Module vtables + resolved service pointers (defined in readilbm.c). */
/* ------------------------------------------------------------------ */

/**
 * @brief Module lifecycle vtable registered under @c LECMODULE=insane_readilbm.
 *
 * Original: readilbm_ModuleVtable (Readilbm.c @ 0x637528).
 */
extern struct lec_module_vtable readilbm_ModuleVtable_637528;

/**
 * @brief 7-slot READANIM vtable registered under @c READANIM=insane_ilbm.
 *
 * Original: readilbm_ReadanimVtable (Readilbm.c @ 0x637538).
 */
extern struct insane_readanim_vtable readilbm_ReadanimVtable_637538;

/* Workspace-memory + file services resolved at Startup. */
extern struct memory_buffers_vtable *readilbm_MemoryService_6C5418;
extern struct stdfile_file_vtable   *readilbm_FileService_6C541C;
extern struct lec_share             *readilbm_Share_6C5420;
extern void                         *readilbm_Config_6C5BF8;

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Registers the LECMODULE lifecycle and READANIM=insane_ilbm vtables.
 * @param share LecShare API singleton.
 * @param param Module config pointer, kept for later GetService lookups.
 * @return Always 0.
 */
int __cdecl readilbm_Init_53BB00(struct lec_share *share, void *param);

/**
 * @brief Unregisters READANIM=insane_ilbm and LECMODULE=insane_readilbm.
 * @return Result of the last UnregisterService call.
 */
int __cdecl readilbm_Shutdown_53BB41(void);

/**
 * @brief Acquires the MEMORY.workspace and FILE.io services.
 * @return 0 on success, -1 if either service is missing (logged).
 */
int __cdecl readilbm_Startup_53BB67(void);

/**
 * @brief Releases the MEMORY.workspace and FILE.io services.
 * @return Result of the last ReleaseService call.
 */
int __cdecl readilbm_Cleanup_53BBE4(void);

/**
 * @brief READANIM slot 0: returns a descriptive string.
 * @param query 0 name ("EA Ilbm (8-bit)"), 1 short description, 2 long description, 100 ".LBM".
 * @return Static string; the empty string for any other query.
 */
char *__cdecl readilbm_GetInfo_53BC0D(int query);

/**
 * @brief READANIM slot 6: tests whether a file is an IFF ILBM.
 * @param filename Path to test.
 * @param pass 0 = extension only, nonzero = extension or FORM/ILBM magic.
 * @return 1 if accepted, 0 otherwise.
 * @details Every pass accepts a case-insensitive @c .lbm extension. When @p pass is nonzero the first
 *          12 bytes must also be @c FORM....ILBM; a PBM file is recognised only by its extension.
 */
int __cdecl readilbm_CanRead_53BCCD(char *filename, int pass);

/**
 * @brief READANIM slot 1: opens an IFF ILBM / PBM file (log name img_readilbm_Open).
 * @param outHandle Receives the handle on success.
 * @param filename Path to the file.
 * @return 0, -101 cannot allocate (logged), -102 not ILBM/PBM (logged), -103 cannot open (not logged),
 *         -106 no BMHD chunk (logged).
 * @details Allocates the 448-byte handle, reads the big-endian form type at offset 8 and accepts ILBM
 *          or PBM. Chunks are skipped (with the odd pad byte) until BMHD, which is parsed; the frame
 *          index is set to 0, the sequenced-file count is stored and the filename copied. The file
 *          stays positioned after BMHD.
 *
 * Original: Readilbm.c
 */
int __cdecl readilbm_Open_53BD92(struct readilbm_handle **outHandle, char *filename);

/**
 * @brief READANIM slot 2: closes the file, frees the handle and NULLs @p *handlePtr; does nothing when
 *        @p *handlePtr is NULL.
 * @param handlePtr Address of the handle pointer.
 *
 * Original: Readilbm.c
 */
void __cdecl readilbm_Close_53C02E(struct readilbm_handle **handlePtr);

/**
 * @brief READANIM slot 3: reports frame size, timing, format and count.
 * @param handle Open ILBM handle.
 * @param outWidth Receives bmhd.w (sign-extended), may be NULL.
 * @param outHeight Receives bmhd.h (sign-extended), may be NULL.
 * @param outDuration Receives the constant 100000, may be NULL.
 * @param outFormat Receives 0 (8-bit palettized), may be NULL.
 * @param outFrameCount Receives the sequenced-file count, may be NULL.
 * @return 0, or -105 for a NULL handle.
 */
int __cdecl readilbm_GetFrameInfo_53C086(struct readilbm_handle *handle, int *outWidth, int *outHeight,
                                         int *outDuration, int *outFormat, int *outFrameCount);

/**
 * @brief READANIM slot 4: decodes the next ILBM frame.
 * @param handle Open ILBM handle.
 * @param bitmap Destination 8-bit bitmap, may be NULL.
 * @param palette Receives the CMAP entries, may be NULL.
 * @return 0 if a BODY chunk was seen (also when it was not decoded), -107 otherwise; later frames
 *         return the OpenAndGetFrame result.
 */
int __cdecl readilbm_GetFrame_53C0ED(struct readilbm_handle *handle, struct insane_bitmap *bitmap,
                                     struct hal_color_rgba *palette);

/**
 * @brief READANIM slot 5: opens an ILBM, decodes frame 0 and closes it.
 * @param bitmap Destination bitmap, may be NULL.
 * @param palette Receives the CMAP entries, may be NULL.
 * @param filename Path to the file.
 * @return Error from Open, else the GetFrame result.
 *
 * Original: Readilbm.c
 */
int __cdecl readilbm_OpenAndGetFrame_53C32A(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                            char *filename);

/* ------------------------------------------------------------------ */
/*  IFF / ILBM machinery.                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Reads an IFF chunk header (tag and size, both big-endian) byte by byte.
 * @param fileHandle FILE.io handle.
 * @param outHeader Receives the tag and the data size.
 *
 * Original: Readilbm.c
 */
void __cdecl readilbm_ReadChunkHeader_53C378(void *fileHandle, struct iff_chunk_header *outHeader);

/**
 * @brief Decodes a PBM (chunky) BODY.
 * @param fileHandle FILE.io handle positioned at the BODY data.
 * @param bmhd Parsed BMHD.
 * @param pixels Destination pixels.
 * @param stride Destination row stride (the caller passes bitmap->width).
 * @param height Destination height.
 * @details Compression 0 reads bmhd.w raw bytes per row, 1 unpacks ByteRun1 rows through @ref
 *          readilbm_UnpackLine_53C57D; any other value returns without decoding. All bmhd.h rows are
 *          consumed; rows below @p height are copied, min(bmhd.w, stride) bytes each.
 *
 * Original: Readilbm.c
 */
void __cdecl readilbm_DecodePBM_53C42A(void *fileHandle, struct ilbm_bmhd *bmhd, uint8_t *pixels, int stride,
                                       int height);

/**
 * @brief Unpacks one ByteRun1 (PackBits) row into @p outBuf.
 * @param fileHandle FILE.io handle.
 * @param lineWidth Bytes wanted.
 * @param outBuf Destination (the shared 2000-byte line buffer).
 * @details @p lineWidth is clamped to 1870. Control < 128 copies control + 1 literal bytes, control >=
 *          128 repeats the next byte 257 - control times; whole packets are written, so the output can
 *          exceed @p lineWidth.
 *
 * Original: Readilbm.c
 */
void __cdecl readilbm_UnpackLine_53C57D(void *fileHandle, int lineWidth, uint8_t *outBuf);

/**
 * @brief Decodes an ILBM (interleaved bitplane) BODY.
 * @param fileHandle FILE.io handle positioned at the BODY data.
 * @param bmhd Parsed BMHD.
 * @param pixels Destination pixels.
 * @param stride Destination row stride (the caller passes bitmap->width).
 * @param height Destination height.
 * @details Each row holds nPlanes plane rows of 2 * ((stride + 15) >> 4) bytes, raw (compression 0) or
 *          ByteRun1 (1); other compression values return without decoding. Rows below @p height are
 *          converted with @ref readilbm_PlanarToChunky_53C769 using width = min(stride, bmhd.w).
 *
 * Original: Readilbm.c
 */
void __cdecl readilbm_DecodeILBM_53C64F(void *fileHandle, struct ilbm_bmhd *bmhd, uint8_t *pixels, int stride,
                                        int height);

/**
 * @brief Converts one row of interleaved bitplanes to 8-bit chunky pixels.
 * @param planes Plane rows, plane k at planes + k * planeRowBytes.
 * @param chunky Destination row.
 * @param nPlanes Number of bitplanes.
 * @param width Pixel count to convert (rounded up to 16).
 * @details planeRowBytes = 2 * ((width + 15) / 16); for every plane byte 8 pixels are written, plane 0
 *          being the least significant bit.
 *
 * Original: Readilbm.c
 */
void __cdecl readilbm_PlanarToChunky_53C769(uint8_t *planes, uint8_t *chunky, int nPlanes, int width);

/**
 * @brief Reads a CMAP chunk into the bytes of a @c hal_color_rgba palette.
 * @param fileHandle FILE.io handle positioned at the CMAP data.
 * @param chunkHeader CMAP chunk header (size = byte count).
 * @param palette Destination bytes of a hal_color_rgba[256].
 * @param maxBytes Source bytes to store (768 from GetFrame).
 * @details Reads chunkHeader->size bytes; the first @p maxBytes are stored and an 0xFF alpha byte is
 *          inserted after every third one, so each RGB triplet becomes a 4-byte entry. Excess bytes are
 *          read and dropped.
 *
 * Original: Readilbm.c
 */
void __cdecl readilbm_ReadCMAP_53C832(void *fileHandle, struct iff_chunk_header *chunkHeader, uint8_t *palette,
                                      int maxBytes);

/**
 * @brief Reads a 20-byte BMHD and byte-swaps its 16-bit fields (w, h, x, y, transparentColor,
 *        pageWidth, pageHeight); byte fields are kept.
 * @param fileHandle FILE.io handle positioned at the BMHD data.
 * @param bmhd Destination BMHD.
 *
 * Original: Readilbm.c
 */
void __cdecl readilbm_ParseBMHD_53C8B7(void *fileHandle, struct ilbm_bmhd *bmhd);

#ifdef __cplusplus
}
#endif
