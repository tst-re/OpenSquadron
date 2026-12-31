#pragma once

/**
 * @file readtga.h
 * @brief READTGA -- the Truevision Targa (.TGA) READANIM sub-reader.
 *
 * One of the format-specific readers that READAUTO auto-detects. @c Init
 * registers the @c LECMODULE=insane_readtga lifecycle module plus the
 * @c READANIM=insane_tga service-type entry (@ref readtga_ReadanimVtable_636688).
 * That second registration is the chain hook: READAUTO's
 * @c GetObjectsOfTypeCount("READANIM") enumerates every @c READANIM object and
 * resolves each one's vtable through @c GetService("READANIM.chainto", ...),
 * so once READTGA has published @c READANIM=insane_tga, READAUTO can probe its
 * @c CanRead, call its @c Open and forward frame ops to it.
 *
 * READTGA decodes Truevision Targa images (18-byte header, optional colour
 * map, 8/16/24/32-bit pixels, raw image types < 9 or RLE types >= 9). The
 * @c imageDescriptor bits 4-5 select the composite: 0x00 @ref bitmap_Blit_533267
 * (reads the source rows bottom-up, i.e. a vertical flip for the bottom-left
 * origin), 0x20 @ref bitmap_BlitUp_52EA80 (straight top-down copy for the
 * top-left origin), 0x10 and 0x30 @ref bitmap_FlipHorizontal_532EFF. Multi-frame
 * animations are numerically-sequenced still files discovered via the shared
 * @ref img_CountSequencedFiles_53CEC0 / @ref img_NextSequencedName_53CF6F
 * helpers.
 *
 * Namespace prefix: readtga_
 * Original source file: Readtga.c (F:\\btm\\INSANE\\source\\image\\Readtga.c)
 */

#include <stddef.h>           /* offsetof */
#include <stdint.h>           /* uint8_t, int16_t, uint16_t */

#include "lecshare/types.h"   /* struct lec_share, struct lec_module_vtable */
#include "insane/memory.h"    /* struct memory_buffers_vtable */
#include "insane/stdfile.h"   /* struct stdfile_file_vtable */
#include "insane/bitmap.h"    /* struct insane_bitmap, struct insane_bitmap_vtable */
#include "insane/services.h"  /* struct insane_readanim_vtable, hal_color_rgba */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

#ifndef TGA_HEADER_DEFINED
#define TGA_HEADER_DEFINED
/**
 * @brief The 18-byte on-disk Truevision Targa header (packed, no magic).
 *
 * Shared layout with the Targa writer (Writtga.c); writetga.h defines the
 * identical struct behind the same include guard.
 *
 * Original: tga_header (18 bytes).
 */
#pragma pack(push, 1)
struct tga_header {
    uint8_t  idLength;          /**< +0x00 Image ID field length. */
    uint8_t  colorMapType;      /**< +0x01 0 = no colour map, 1 = colour map present. */
    uint8_t  imageType;         /**< +0x02 1/2/3 raw, 9/10/11 RLE. */
    uint16_t colorMapOrigin;    /**< +0x03 First colour-map entry index. */
    uint16_t colorMapLength;    /**< +0x05 Colour-map entry count. */
    uint8_t  colorMapEntrySize; /**< +0x07 Bits per colour-map entry (15/16/24/32). */
    int16_t  xOrigin;           /**< +0x08 Image X origin. */
    int16_t  yOrigin;           /**< +0x0A Image Y origin. */
    uint16_t width;             /**< +0x0C Image width in pixels. */
    uint16_t height;            /**< +0x0E Image height in pixels. */
    uint8_t  bitsPerPixel;      /**< +0x10 Pixel depth (8/16/24/32). */
    uint8_t  imageDescriptor;   /**< +0x11 Bits 4-5 = origin (row/column order). */
};
#pragma pack(pop)
_Static_assert(sizeof(struct tga_header) == 18, "tga_header must be 18 bytes");
_Static_assert(offsetof(struct tga_header, colorMapType) == 0x01, "tga_header.colorMapType @ 0x01");
_Static_assert(offsetof(struct tga_header, imageType) == 0x02, "tga_header.imageType @ 0x02");
_Static_assert(offsetof(struct tga_header, colorMapOrigin) == 0x03, "tga_header.colorMapOrigin @ 0x03");
_Static_assert(offsetof(struct tga_header, colorMapLength) == 0x05, "tga_header.colorMapLength @ 0x05");
_Static_assert(offsetof(struct tga_header, colorMapEntrySize) == 0x07, "tga_header.colorMapEntrySize @ 0x07");
_Static_assert(offsetof(struct tga_header, xOrigin) == 0x08, "tga_header.xOrigin @ 0x08");
_Static_assert(offsetof(struct tga_header, yOrigin) == 0x0A, "tga_header.yOrigin @ 0x0A");
_Static_assert(offsetof(struct tga_header, width) == 0x0C, "tga_header.width @ 0x0C");
_Static_assert(offsetof(struct tga_header, height) == 0x0E, "tga_header.height @ 0x0E");
_Static_assert(offsetof(struct tga_header, bitsPerPixel) == 0x10, "tga_header.bitsPerPixel @ 0x10");
_Static_assert(offsetof(struct tga_header, imageDescriptor) == 0x11, "tga_header.imageDescriptor @ 0x11");
#endif /* TGA_HEADER_DEFINED */

/** @brief The file is shorter than its header, or the picture is too large. The log names it. */
#define READTGA_ERROR_PICTURE (-108)

/** @brief Largest width and height of a picture. Guard: keeps the size of the work bitmap within an int. */
#define READTGA_MAX_SIDE 16384

/**
 * @brief 430-byte Targa reader handle returned by @ref readtga_Open_53770D.
 *
 * The on-disk header (read in one 18-byte block), then the open FILE.io
 * stream, the frame-walk index, the sequenced-file count and two 200-byte
 * filename buffers. Packed: @c fileHandle sits at the unaligned offset 0x12.
 *
 * Original: readtga_handle (Readtga.c, 430 bytes, allocated at line 205).
 */
#pragma pack(push, 1)
struct readtga_handle {
    struct tga_header header;   /**< +0x00 On-disk Targa header. */
    void    *fileHandle;        /**< +0x12 Open FILE.io stream. */
    int      frameIndex;        /**< +0x16 Next frame to decode. */
    int      totalFrames;       /**< +0x1A Sequenced-file count. */
    char     filename[200];     /**< +0x1E Current sequence-member path. */
    char     nextFilename[200]; /**< +0xE6 Next sequenced name scratch buffer. */
};
#pragma pack(pop)
_Static_assert(sizeof(struct readtga_handle) == 430, "readtga_handle must be 430 bytes");
_Static_assert(offsetof(struct readtga_handle, header) == 0x00, "readtga_handle.header @ 0x00");
_Static_assert(offsetof(struct readtga_handle, fileHandle) == 0x12, "readtga_handle.fileHandle @ 0x12");
_Static_assert(offsetof(struct readtga_handle, frameIndex) == 0x16, "readtga_handle.frameIndex @ 0x16");
_Static_assert(offsetof(struct readtga_handle, totalFrames) == 0x1A, "readtga_handle.totalFrames @ 0x1A");
_Static_assert(offsetof(struct readtga_handle, filename) == 0x1E, "readtga_handle.filename @ 0x1E");
_Static_assert(offsetof(struct readtga_handle, nextFilename) == 0xE6, "readtga_handle.nextFilename @ 0xE6");

/* ------------------------------------------------------------------ */
/*  Module vtables + service slots (defined in readtga.c).             */
/* ------------------------------------------------------------------ */

/**
 * @brief Module lifecycle vtable registered under @c LECMODULE=insane_readtga.
 *
 * Original: readtga_ModuleVtable (Readtga.c @ 0x636678).
 */
extern struct lec_module_vtable readtga_ModuleVtable_636678;

/**
 * @brief 7-slot READANIM sub-reader vtable registered under
 *        @c READANIM=insane_tga.
 *
 * Original: readtga_ReadanimVtable (Readtga.c @ 0x636688).
 */
extern struct insane_readanim_vtable readtga_ReadanimVtable_636688;

/* Workspace-memory + file + bitmap services resolved at Startup. */
extern struct memory_buffers_vtable *readtga_MemoryService_6C53A8;
extern struct stdfile_file_vtable   *readtga_FileService_6C53AC;
extern struct insane_bitmap_vtable  *readtga_BitmapService_6C53B0;
extern struct lec_share             *readtga_Share_6C53B4;
extern void                         *readtga_Config_6C53B8;

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Registers the LECMODULE lifecycle and the READANIM=insane_tga sub-reader service vtables.
 * @param share LecShare API singleton.
 * @param param Module config, forwarded to GetService by Startup.
 * @return Always 0.
 */
int __cdecl readtga_Init_5374B0(struct lec_share *share, void *param);

/**
 * @brief Unregisters the READANIM and LECMODULE services.
 * @return Result of the last UnregisterService call.
 */
int __cdecl readtga_Shutdown_5374F1(void);

/**
 * @brief Acquires the MEMORY.workspace, FILE.io and BITMAP.work services.
 * @return 0 on success, -1 (after logging the first missing service) otherwise.
 */
int __cdecl readtga_Startup_537517(void);

/**
 * @brief Releases the MEMORY, FILE and BITMAP services.
 * @return Result of the last ReleaseService call.
 */
int __cdecl readtga_Cleanup_5375CF(void);

/**
 * @brief READANIM slot 0: returns a module info string.
 * @param query 0 name ("Targa"), 1 short description, 2 long description, 100 the extension (".TGA").
 * @return The info string, or the module's empty string for any other query.
 */
char *__cdecl readtga_GetInfo_53760B(int query);

/**
 * @brief READANIM slot 6: accepts a file by its ".tga" extension only.
 * @param filename Path of the candidate file.
 * @return 1 if the name is longer than 3 and ends in ".tga" (case-insensitive), else 0.
 * @details Takes a single argument; the pass number READAUTO pushes as a second argument is never read
 *          (no magic test).
 */
int __cdecl readtga_CanRead_5376CB(char *filename);

/**
 * @brief READANIM slot 1: opens a Targa image.
 * @param outHandle Receives the new handle on success.
 * @param filename Path of the TGA file.
 * @return 0 ok, -1 allocation failed, -103 file not opened, @ref READTGA_ERROR_PICTURE file too short
 *         or picture too large (logged).
 * @details Allocates the 430-byte handle, opens the file "rb", reads the 18-byte header (of its values only
 *          the size is checked), counts the numerically sequenced sibling files and remembers the file name.
 *
 * Original: Readtga.c
 */
int __cdecl readtga_Open_53770D(struct readtga_handle **outHandle, char *filename);

/**
 * @brief READANIM slot 2: closes the file, frees the handle and NULLs the caller's pointer.
 * @param handlePtr Address of the handle pointer; NULL or *NULL is ignored.
 *
 * Original: Readtga.c
 */
void __cdecl readtga_Close_537855(struct readtga_handle **handlePtr);

/**
 * @brief READANIM slot 3: reports frame size, duration, bitmap format and frame count.
 * @param handle Open handle.
 * @param outWidth Receives the header width, may be NULL.
 * @param outHeight Receives the header height, may be NULL.
 * @param outDuration Receives 100000, may be NULL.
 * @param outFormat Receives the bitmap format, may be NULL.
 * @param outFrameCount Receives the sequenced-file count, may be NULL.
 * @return 0, or -105 for a NULL handle.
 * @details Format by header bitsPerPixel: <= 8 -> 0, 9..15 -> 2, 16 -> 5, 17..24 -> 4, > 24 -> 6. 16
 *          bpp reports format 5 although GetFrame creates a format-2 work bitmap for it.
 */
int __cdecl readtga_GetFrameInfo_5378BB(struct readtga_handle *handle, int *outWidth, int *outHeight,
                                        int *outDuration, int *outFormat, int *outFrameCount);

/**
 * @brief READANIM slot 4: decodes a Targa frame and/or its colour map.
 * @param handle Open handle (frameIndex is advanced).
 * @param bitmap Destination bitmap, may be NULL (colour map only).
 * @param palette 256-entry RGBA palette, may be NULL.
 * @return 0 ok, -101 work bitmap not created, or the OpenAndGetFrame result for later frames.
 * @details A file that ends early gives the picture up to there and 0; the rest is black, and the log of the game names
 *          the file.
 */
int __cdecl readtga_GetFrame_537992(struct readtga_handle *handle, struct insane_bitmap *bitmap,
                                    struct hal_color_rgba *palette);

/**
 * @brief Decode run-length packets into a buffer.
 * @param fileHandle File, at the first packet.
 * @param outBuf Buffer for @p pixelCount pixels.
 * @param bytesPerPixel 1 to 4.
 * @param pixelCount Pixels to decode. A packet with more pixels is cut there.
 * @return 0, or -1 when the file ends first; the rest of the buffer is then unchanged.
 *
 * Original: Readtga.c
 */
int __cdecl readtga_DecodeRLE_537FAF(void *fileHandle, void *outBuf, int bytesPerPixel, int pixelCount);

/**
 * @brief READANIM slot 5: Open + GetFrame + Close for one file.
 * @param bitmap Destination bitmap, may be NULL.
 * @param palette 256-entry RGBA palette, may be NULL.
 * @param filename Path of the TGA file.
 * @return The Open error, else the GetFrame result.
 *
 * Original: Readtga.c
 */
int __cdecl readtga_OpenAndGetFrame_538195(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                           char *filename);

#ifdef __cplusplus
}
#endif
