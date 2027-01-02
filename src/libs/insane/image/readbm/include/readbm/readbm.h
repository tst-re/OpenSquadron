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

/** @brief How the pixels are stored: @c compression of @ref readbm_handle. */
enum readbm_compression
{
    READBM_COMPRESSION_NONE = 0,
    READBM_COMPRESSION_RLE = 1,
    READBM_COMPRESSION_RLE_2 = 2 /**< Read the same way; no file of the game has it. */
};

/** @brief Palette at the end of the file: @c paletteType of @ref readbm_handle. Other values: no palette. */
enum readbm_palette_type
{
    READBM_PALETTE_RGB = 2, /**< 256 entries of 3 bytes. */
    READBM_PALETTE_RGBA = 3 /**< 256 entries of 4 bytes. */
};

/** @brief Kind of the pixels: @c colorModel of @ref readbm_handle. */
enum readbm_color_model
{
    READBM_COLOR_INDEXED = 0,
    READBM_COLOR_RGB = 1,
    READBM_COLOR_RGBA = 2,
    READBM_COLOR_UNKNOWN_03 = 3, /**< The original makes a bitmap of it but cannot convert it; refused. */
    READBM_COLOR_UNKNOWN_04 = 4  /**< As 3. */
};

/** @brief The file is damaged or of a kind that is not supported. The log names it. */
#define READBM_ERROR_PICTURE (-108)

/** @brief Guard: largest width and height of a frame. Keeps the size of the work bitmap within an int. */
#define READBM_MAX_SIDE 16384

/** @brief Guard: largest number of frames. The callers make room for all of them before they read the first. */
#define READBM_MAX_FRAMES 1000

/** @brief Room for the path in @ref readbm_handle. */
#define READBM_MAX_PATH 200

/**
 * @brief BM reader handle returned by @ref readbm_Open_5384DF.
 *
 * The first 128 bytes are the header of the file. @c width and @c height are
 * the 8 bytes in front of the pixels of the current frame.
 *
 * Original: readbm_handle (Readbm.c, 144 bytes, without @c filename).
 */
struct readbm_handle {
    char     magic[4];                    /**< +0x00 "BM  ". */
    uint32_t unk_04;                      /**< +0x04 Never read; 10 in the files of the game. */
    uint32_t compression;                 /**< +0x08 @ref readbm_compression */
    uint32_t paletteType;                 /**< +0x0C @ref readbm_palette_type */
    uint32_t frameCount;                  /**< +0x10 1 to @ref READBM_MAX_FRAMES. */
    uint32_t reserved_14;                 /**< +0x14 Never read. */
    uint32_t reserved_18;                 /**< +0x18 Never read. */
    uint32_t reserved_1C;                 /**< +0x1C Never read. */
    uint32_t colorModel;                  /**< +0x20 @ref readbm_color_model */
    uint32_t bitsPerPixel;                /**< +0x24 */
    struct insane_bitmap_format format;   /**< +0x28 Channels of RGB and RGBA pixels. */
    uint8_t reserved_58[40];              /**< +0x58 Never read. */
    uint32_t width;                       /**< +0x80 Width of the current frame. */
    uint32_t height;                      /**< +0x84 Height of the current frame. */
    void    *fileHandle;                  /**< +0x88 Open FILE.io stream. */
    uint32_t frameIndex;                  /**< +0x8C Next frame to decode. */
    char filename[READBM_MAX_PATH];       /**< +0x90 Port change: path for the log, cut to its room. */
};
_Static_assert(offsetof(struct readbm_handle, compression) == 0x08, "readbm_handle.compression @ 0x08");
_Static_assert(offsetof(struct readbm_handle, paletteType) == 0x0C, "readbm_handle.paletteType @ 0x0C");
_Static_assert(offsetof(struct readbm_handle, frameCount) == 0x10, "readbm_handle.frameCount @ 0x10");
_Static_assert(offsetof(struct readbm_handle, colorModel) == 0x20, "readbm_handle.colorModel @ 0x20");
_Static_assert(offsetof(struct readbm_handle, bitsPerPixel) == 0x24, "readbm_handle.bitsPerPixel @ 0x24");
_Static_assert(offsetof(struct readbm_handle, format) == 0x28, "readbm_handle.format @ 0x28");
_Static_assert(offsetof(struct readbm_handle, format) + offsetof(struct insane_bitmap_format, bLoss) == 0x48,
               "readbm_handle.format.bLoss @ 0x48");
_Static_assert(offsetof(struct readbm_handle, reserved_58) == 0x58, "readbm_handle.reserved_58 @ 0x58");
_Static_assert(offsetof(struct readbm_handle, width) == 0x80, "readbm_handle.width @ 0x80");
_Static_assert(offsetof(struct readbm_handle, height) == 0x84, "readbm_handle.height @ 0x84");
_Static_assert(offsetof(struct readbm_handle, fileHandle) == 0x88, "readbm_handle.fileHandle @ 0x88");
_Static_assert(offsetof(struct readbm_handle, frameIndex) == 0x8C, "readbm_handle.frameIndex @ 0x8C");
_Static_assert(offsetof(struct readbm_handle, filename) == 0x90, "readbm_handle.filename @ 0x90");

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
 * @brief READANIM slot 1: opens a BM image and checks its header.
 * @param outHandle Receives the new handle on success; the caller closes it with @ref readbm_Close_538724.
 * @param filename Path of the BM file.
 * @return 0 ok, -1 allocation failed, -102 bad magic, -103 file not opened, @ref READBM_ERROR_PICTURE file too short or
 *         header with wrong values. The log names a file that is refused, not a missing one.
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
 * @param outFormat Receives the @ref bitmap_pixel_format the caller is to create, may be NULL.
 * @param outFrameCount Receives the number of frames, may be NULL.
 * @return 0, or -105 for a NULL handle.
 */
int __cdecl readbm_GetFrameInfo_538790(struct readbm_handle *handle, int *outWidth, int *outHeight,
                                       int *outDuration, int *outFormat, int *outFrameCount);

/**
 * @brief READANIM slot 4: decodes the next BM frame and/or the palette.
 * @param handle Open handle; each call goes on by one frame.
 * @param bitmap Destination bitmap in any format, may be NULL (palette only). NULL does not skip the pixels, so a
 *               frame after it cannot be read.
 * @param palette 256-entry RGBA palette, may be NULL. Not changed for RGB and RGBA pixels without a palette.
 * @return 0 ok, -1 past the last frame, -101 work bitmap not created, @ref READBM_ERROR_PICTURE the file ends too early
 *         or a later frame has a wrong size (both in the log).
 */
int __cdecl readbm_GetFrame_538902(struct readbm_handle *handle, struct insane_bitmap *bitmap,
                                   struct hal_color_rgba *palette);

/**
 * @brief Decodes BM run-length packets into a buffer.
 * @param fileHandle FILE.io handle positioned at the packed size in front of the packets.
 * @param outBuf Destination with room for @p pixelCount pixels; never written past that.
 * @param bytesPerPixel Pixel size in bytes, 1 to 4.
 * @param pixelCount Number of pixels to produce.
 * @return 0 when all pixels were read, -1 when the file ends before.
 * @see docs/formats/bm.md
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
