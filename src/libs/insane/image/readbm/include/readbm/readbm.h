#pragma once

/**
 * @file readbm.h
 * @brief READBM -- the "Std (Jedi Knight) BM" READANIM sub-reader.
 *
 * One of the format-specific readers that READAUTO auto-detects: it registers
 * the @c LECMODULE=insane_readbm lifecycle module and the
 * @c READANIM=insane_bm service-type entry (@ref readbm_ReadanimVtable_636950),
 * which READAUTO enumerates through @c READANIM.chainto. The game's fonts
 * (STARTUP.S *.BM) are read through it.
 *
 * READBM decodes the LucasArts / Factor 5 "Std BM" image container (4-byte
 * @c "BM  " magic, not the Windows .BMP format). A 128-byte header describes
 * the colour model, bits per pixel, channel layout, palette type, frame count
 * and compression; every frame starts with an 8-byte width / height record.
 * Pixel data is raw or RLE (@ref readbm_DecodeRLE_538EE3). GetFrame creates a
 * work @ref insane_bitmap of the BM's format, fills it, blits it into the
 * caller's bitmap and optionally reads the palette from the end of the file.
 *
 * Namespace prefix: readbm_
 * Original source file: Readbm.c (F:\\btm\\INSANE\\source\\image\\Readbm.c)
 */

#include <stddef.h>           /* offsetof */
#include <stdint.h>           /* uint8_t, uint32_t */

#include "lecshare/types.h"   /* struct lec_share, struct lec_module_vtable */
#include "insane/memory.h"    /* struct memory_buffers_vtable */
#include "insane/stdfile.h"   /* struct stdfile_file_vtable */
#include "insane/bitmap.h"    /* struct insane_bitmap, struct insane_bitmap_format, struct insane_bitmap_vtable */
#include "insane/services.h"  /* struct insane_readanim_vtable, hal_color_rgba */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

#ifndef INSANE_BITMAP_FORMAT_RGB_DEFINED
#define INSANE_BITMAP_FORMAT_RGB_DEFINED
/**
 * @brief The first 9 ints of @ref insane_bitmap_format (red, green and blue
 *        bits / shifts / losses, no alpha).
 *
 * GetFrame passes a copy of this 36-byte block to bitmap_CreateEx for colour
 * models 1, 3 and 4; bitmap_CreateEx copies only 0x24 bytes for the colour
 * models it creates from them (1, 3, 5).
 *
 * Original: insane_bitmap_format_rgb (36 bytes).
 */
struct insane_bitmap_format_rgb {
    int rBits;   /**< +0x00 */
    int gBits;   /**< +0x04 */
    int bBits;   /**< +0x08 */
    int rShift;  /**< +0x0C */
    int gShift;  /**< +0x10 */
    int bShift;  /**< +0x14 */
    int rLoss;   /**< +0x18 */
    int gLoss;   /**< +0x1C */
    int bLoss;   /**< +0x20 */
};
_Static_assert(sizeof(struct insane_bitmap_format_rgb) == 36, "insane_bitmap_format_rgb must be 36 bytes");
_Static_assert(offsetof(struct insane_bitmap_format_rgb, bLoss) == offsetof(struct insane_bitmap_format, bLoss),
               "insane_bitmap_format_rgb must be a prefix of insane_bitmap_format");
#endif /* INSANE_BITMAP_FORMAT_RGB_DEFINED */

/**
 * @brief 144-byte BM reader handle returned by @ref readbm_Open_5384DF.
 *
 * The first 128 bytes are the on-disk header (read in one block; the magic is
 * checked bytewise as big-endian 'BM  '). @c width / @c height hold the current
 * frame's 8-byte dimension record. @c fileHandle is the open FILE.io stream
 * and @c frameIndex the next frame to decode.
 *
 * Original: readbm_handle (Readbm.c, 144 bytes, allocated at line 212).
 */
struct readbm_handle {
    char     magic[4];                    /**< +0x00 "BM  ". */
    uint32_t unknown_04;                  /**< +0x04 Never read. */
    uint32_t compression;                 /**< +0x08 0 = raw, 1/2 = RLE. */
    uint32_t paletteType;                 /**< +0x0C 2 = 768-byte RGB, 3 = 1024-byte RGBA, at the file end. */
    uint32_t frameCount;                  /**< +0x10 */
    uint32_t unknown_14;                  /**< +0x14 Never read. */
    uint32_t unknown_18;                  /**< +0x18 Never read. */
    uint32_t unknown_1C;                  /**< +0x1C Never read. */
    uint32_t colorModel;                  /**< +0x20 0 indexed, 1 RGB, 2 RGBA, 3, 4. */
    uint32_t bitsPerPixel;                /**< +0x24 */
    struct insane_bitmap_format format;   /**< +0x28 Channel layout. */
    uint8_t  reserved[40];                /**< +0x58 Rest of the 128-byte header. */
    uint32_t width;                       /**< +0x80 Current frame width. */
    uint32_t height;                      /**< +0x84 Current frame height. */
    void    *fileHandle;                  /**< +0x88 Open FILE.io stream. */
    uint32_t frameIndex;                  /**< +0x8C Next frame to decode. */
};
_Static_assert(sizeof(struct readbm_handle) == 144, "readbm_handle must be 144 bytes");
_Static_assert(offsetof(struct readbm_handle, compression) == 0x08, "readbm_handle.compression @ 0x08");
_Static_assert(offsetof(struct readbm_handle, paletteType) == 0x0C, "readbm_handle.paletteType @ 0x0C");
_Static_assert(offsetof(struct readbm_handle, frameCount) == 0x10, "readbm_handle.frameCount @ 0x10");
_Static_assert(offsetof(struct readbm_handle, colorModel) == 0x20, "readbm_handle.colorModel @ 0x20");
_Static_assert(offsetof(struct readbm_handle, bitsPerPixel) == 0x24, "readbm_handle.bitsPerPixel @ 0x24");
_Static_assert(offsetof(struct readbm_handle, format) == 0x28, "readbm_handle.format @ 0x28");
_Static_assert(offsetof(struct readbm_handle, format) + offsetof(struct insane_bitmap_format, bLoss) == 0x48,
               "readbm_handle.format.bLoss @ 0x48");
_Static_assert(offsetof(struct readbm_handle, reserved) == 0x58, "readbm_handle.reserved @ 0x58");
_Static_assert(offsetof(struct readbm_handle, width) == 0x80, "readbm_handle.width @ 0x80");
_Static_assert(offsetof(struct readbm_handle, height) == 0x84, "readbm_handle.height @ 0x84");
_Static_assert(offsetof(struct readbm_handle, fileHandle) == 0x88, "readbm_handle.fileHandle @ 0x88");
_Static_assert(offsetof(struct readbm_handle, frameIndex) == 0x8C, "readbm_handle.frameIndex @ 0x8C");

/* ------------------------------------------------------------------ */
/*  Module vtables + service slots (defined in readbm.c).              */
/* ------------------------------------------------------------------ */

/**
 * @brief Module lifecycle vtable registered under @c LECMODULE=insane_readbm.
 *
 * Original: readbm_ModuleVtable (Readbm.c @ 0x636940).
 */
extern struct lec_module_vtable readbm_ModuleVtable_636940;

/**
 * @brief 7-slot READANIM sub-reader vtable registered under
 *        @c READANIM=insane_bm.
 *
 * Original: readbm_ReadanimVtable (Readbm.c @ 0x636950).
 */
extern struct insane_readanim_vtable readbm_ReadanimVtable_636950;

/* Workspace-memory + file + bitmap services resolved at Startup. */
extern struct memory_buffers_vtable *readbm_MemoryService_6C53C0;
extern struct stdfile_file_vtable   *readbm_FileService_6C53C4;
extern struct insane_bitmap_vtable  *readbm_BitmapService_6C53C8;
extern struct lec_share             *readbm_Share_6C53CC;
extern void                         *readbm_Config_6C53D0;

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Registers the LECMODULE lifecycle and the READANIM=insane_bm sub-reader service vtables.
 * @param share LecShare API singleton.
 * @param param Module config, forwarded to GetService by Startup.
 * @return Always 0.
 */
int __cdecl readbm_Init_5381F0(struct lec_share *share, void *param);

/**
 * @brief Unregisters the READANIM and LECMODULE services.
 * @return Result of the last UnregisterService call.
 */
int __cdecl readbm_Shutdown_538231(void);

/**
 * @brief Acquires the MEMORY.workspace, FILE.io and BITMAP.workspace services.
 * @return 0 on success, -1 (after logging the first missing service) otherwise.
 */
int __cdecl readbm_Startup_538257(void);

/**
 * @brief Releases the MEMORY, FILE and BITMAP services.
 * @return Result of the last ReleaseService call.
 */
int __cdecl readbm_Cleanup_53830F(void);

/**
 * @brief READANIM slot 0: returns a module info string.
 * @param query 0 name ("Std BM"), 1 short description, 2 long description, 100 the extension (".BM").
 * @return The info string, or the module's empty string for any other query.
 */
char *__cdecl readbm_GetInfo_53834B(int query);

/**
 * @brief READANIM slot 6: decides whether this reader handles a file.
 * @param filename Path of the candidate file.
 * @param pass 0 = extension only, non-zero = extension or magic.
 * @return 1 if the file is a BM, 0 otherwise.
 * @details Any pass accepts a case-insensitive ".bm" suffix (name longer than 3). On a non-zero pass
 *          the first 4 bytes are also compared big-endian with 'BM '.
 */
int __cdecl readbm_CanRead_53840B(char *filename, int pass);

/**
 * @brief READANIM slot 1: opens a BM image.
 * @param outHandle Receives the new handle on success.
 * @param filename Path of the BM file.
 * @return 0 ok, -1 allocation failed, -102 bad magic, -103 file not opened.
 * @details Allocates the 144-byte handle, opens the file "rb", reads the 128-byte header and the first
 *          frame's 8-byte width / height record, then checks the magic 'BM '.
 *
 * Original: Readbm.c
 */
int __cdecl readbm_Open_5384DF(struct readbm_handle **outHandle, char *filename);

/**
 * @brief READANIM slot 2: closes the file, frees the handle and NULLs the caller's pointer.
 * @param handlePtr Address of the handle pointer; NULL or *NULL is ignored.
 *
 * Original: Readbm.c
 */
void __cdecl readbm_Close_538724(struct readbm_handle **handlePtr);

/**
 * @brief READANIM slot 3: reports frame size, duration, bitmap format and frame count.
 * @param handle Open handle.
 * @param outWidth Receives the current frame width, may be NULL.
 * @param outHeight Receives the current frame height, may be NULL.
 * @param outDuration Receives 100000, may be NULL.
 * @param outFormat Receives the bitmap format, may be NULL.
 * @param outFrameCount Receives the header frameCount, may be NULL.
 * @return 0, or -105 for a NULL handle.
 * @details Format from colorModel / bitsPerPixel / bLoss: model 0 -> 0; model 1 -> 2/3/4 for
 *          15/16/other bpp (7/8/9 when bLoss != 0); model 2 -> 5/6 for 16/other bpp (10/11 with bLoss);
 *          models 3 and 4 -> 6; other models leave @p *outFormat untouched.
 */
int __cdecl readbm_GetFrameInfo_538790(struct readbm_handle *handle, int *outWidth, int *outHeight,
                                       int *outDuration, int *outFormat, int *outFrameCount);

/**
 * @brief READANIM slot 4: decodes the next BM frame and/or the palette.
 * @param handle Open handle (frameIndex is advanced).
 * @param bitmap Destination bitmap, may be NULL (palette only).
 * @param palette 256-entry RGBA palette, may be NULL.
 * @return 0 ok, -1 past the last frame, -101 work bitmap not created (logged).
 */
int __cdecl readbm_GetFrame_538902(struct readbm_handle *handle, struct insane_bitmap *bitmap,
                                   struct hal_color_rgba *palette);

/**
 * @brief Decodes BM RLE pixel data into a buffer.
 * @param fileHandle FILE.io handle positioned at the packed size.
 * @param outBuf Destination pixel buffer.
 * @param bytesPerPixel Pixel size in bytes.
 * @param pixelCount Number of pixels to produce.
 * @return Always 0.
 * @details Reads and ignores a 4-byte little-endian packed size, then packets: opcode byte, count =
 *          (opcode >> 1) + 1; bit 0 set = one pixel repeated count times, clear = count literal pixels.
 *          A negative opcode (EOF) ends the loop. @p bytesPerPixel 1..4; any other value decodes
 *          nothing.
 *
 * Original: Readbm.c
 */
int __cdecl readbm_DecodeRLE_538EE3(void *fileHandle, void *outBuf, int bytesPerPixel, int pixelCount);

/**
 * @brief READANIM slot 5: Open + GetFrame + Close for one file.
 * @param bitmap Destination bitmap, may be NULL.
 * @param palette 256-entry RGBA palette, may be NULL.
 * @param filename Path of the BM file.
 * @return The Open error, else the GetFrame result.
 */
int __cdecl readbm_OpenAndGetFrame_539294(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                          char *filename);

#ifdef __cplusplus
}
#endif
