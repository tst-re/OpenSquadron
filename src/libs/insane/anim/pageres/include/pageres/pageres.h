#pragma once

/**
 * @file pageres.h
 * @brief PAGERES -- the ANIMRES service. Decodes a "page resource": a
 *        paletted multi-frame sprite sheet, sliced into individual frames
 *        (glyphs) whose rectangles are found by scanning for a
 *        background-colour grid.
 *
 * The module registers two LecShare services:
 *   - @c LECMODULE=insane_pageres  -- lifecycle vtable.
 *   - @c ANIMRES=insane_page       -- the 8-slot @ref insane_animres_vtable
 *                                     (@ref pageres_AnimResVtable_632780)
 *                                     that font / graphics code uses to
 *                                     Open / Render / query frame metrics.
 *
 * Two load paths feed @ref pageres_Open_50AC88:
 *   - Inline "PRes" blobs (@ref pageres_OpenPres_50AF0F): a big-endian
 *     @ref pres_header followed by an RLE pixel stream (pageres/rle.h).
 *   - Image files read through the @c READANIM.images service.
 * Both slice the sheet with @ref pageres_ParseFrame_50B3F3.
 *
 * The original Open, OpenPres, Startup, Render, ParseFrame and GetPixel are
 * register-call functions whose EBX (and for ParseFrame / GetPixel ECX) is
 * only a pass-through to the bitmap kernels, where BL/BH are scratch. The
 * port signatures are the cdecl stack signatures; the blit kernels get 0 for
 * the EBX slot (EBX is never read).
 *
 * Namespace prefix: pageres_
 * Original source file: Pageres.c (F:\btm\INSANE\source\ANIMATE\Pageres.c)
 */

#include <stddef.h>          /* offsetof for the layout guards */

#include "hal/types.h"       /* struct hal_color_rgba */
#include "insane/bitmap.h"   /* struct insane_bitmap, struct rect_xywh, vtables */
#include "insane/memory.h"   /* struct memory_buffers_vtable */
#include "lecshare/types.h"  /* struct lec_share, struct lec_module_vtable */
#include "insane/services.h" /* struct insane_animres_vtable, struct insane_readanim_vtable */
#include "pageres/rle.h"     /* rle_DecodeBytes_550B80 and the rle_* codec */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief A decoded page resource: the sheet bitmap, two palettes and the
 *        per-frame rectangles.
 *
 * The fixed part is 0x808 bytes; @c frameEntries is a trailing array of
 * @c frameCount rectangles. Open and OpenPres allocate
 * @c 16 * frameCount + 0x818 bytes, one rectangle more than they fill.
 *
 * @c palette is the sheet palette with every alpha byte replaced by the
 * entry index (the masked blit reads the index back from it). @c palette2
 * is the composite palette: Open copies the sheet palette and forces the
 * alpha bytes to 0xFF (0 for entry 255) when every source alpha is >= 0xFE;
 * OpenPres never writes it.
 *
 * Original: pageres_handle (Pageres.c).
 */
/* C4200 flags the C99 flexible array members of pageres_handle and pres_header. */
#pragma warning(push)
#pragma warning(disable: 4200)
struct pageres_handle {
    int                    frameCount;      /**< +0x000 Number of frames. */
    struct insane_bitmap  *bitmap;          /**< +0x004 Sheet bitmap. */
    struct hal_color_rgba  palette[256];    /**< +0x008 Blit palette (alpha = index). */
    struct hal_color_rgba  palette2[256];   /**< +0x408 Composite palette. */
    struct rect_xywh       frameEntries[];  /**< +0x808 Frame rectangles in the sheet. */
};
_Static_assert(sizeof(struct pageres_handle) == 0x808, "pageres_handle fixed part must be 0x808 bytes");
_Static_assert(offsetof(struct pageres_handle, frameCount) == 0x000, "pageres_handle.frameCount @ 0x000");
_Static_assert(offsetof(struct pageres_handle, bitmap) == 0x004, "pageres_handle.bitmap @ 0x004");
_Static_assert(offsetof(struct pageres_handle, palette) == 0x008, "pageres_handle.palette @ 0x008");
_Static_assert(offsetof(struct pageres_handle, palette2) == 0x408, "pageres_handle.palette2 @ 0x408");
_Static_assert(offsetof(struct pageres_handle, frameEntries) == 0x808, "pageres_handle.frameEntries @ 0x808");

#pragma pack(push, 1)
/**
 * @brief Header of an inline "PRes" blob (packed, 0x422 bytes).
 *
 * Width, height and both sizes are big-endian. @c pixelData is the RLE
 * stream decoded with rle_DecodeBytes_550B80 into @c unpackedSize bytes.
 * @c packedSize is the stream length; OpenPres reads it but never uses it.
 *
 * Original: pres_header (Pageres.c).
 */
struct pres_header {
    char                  magic[4];       /**< +0x000 "PRes". */
    char                  field_04[6];    /**< +0x004 Not read. */
    unsigned short        width;          /**< +0x00A Sheet width (big-endian). */
    unsigned short        height;         /**< +0x00C Sheet height (big-endian). */
    char                  field_0E[2];    /**< +0x00E Not read. */
    unsigned int          packedSize;     /**< +0x010 RLE stream length (big-endian, not used). */
    unsigned int          unpackedSize;   /**< +0x014 Decoded byte count (big-endian). */
    char                  field_18[10];   /**< +0x018 Not read. */
    struct hal_color_rgba palette[256];   /**< +0x022 Sheet palette. */
    unsigned char         pixelData[];    /**< +0x422 RLE pixel stream. */
};
#pragma pack(pop)
#pragma warning(pop)
_Static_assert(sizeof(struct pres_header) == 0x422, "pres_header must be 0x422 (1058) bytes");
_Static_assert(offsetof(struct pres_header, magic) == 0x000, "pres_header.magic @ 0x000");
_Static_assert(offsetof(struct pres_header, width) == 0x00A, "pres_header.width @ 0x00A");
_Static_assert(offsetof(struct pres_header, height) == 0x00C, "pres_header.height @ 0x00C");
_Static_assert(offsetof(struct pres_header, packedSize) == 0x010, "pres_header.packedSize @ 0x010");
_Static_assert(offsetof(struct pres_header, unpackedSize) == 0x014, "pres_header.unpackedSize @ 0x014");
_Static_assert(offsetof(struct pres_header, palette) == 0x022, "pres_header.palette @ 0x022");
_Static_assert(offsetof(struct pres_header, pixelData) == 0x422, "pres_header.pixelData @ 0x422");

/* ------------------------------------------------------------------ */
/*  Module globals (defined in pageres.c)                              */
/* ------------------------------------------------------------------ */

/** @brief Lifecycle vtable registered under @c LECMODULE=insane_pageres. */
extern struct lec_module_vtable      pageres_ModuleVtable_632770;
/** @brief Service vtable registered under @c ANIMRES=insane_page. */
extern struct insane_animres_vtable  pageres_AnimResVtable_632780;

/** @brief MEMORY.workspace service (Alloc/Free), acquired at Startup. */
extern struct memory_buffers_vtable  *pageres_MemoryService_6B0F60;
/** @brief BITMAP.storage service (Create/Free), acquired at Startup. */
extern struct insane_bitmap_vtable   *pageres_BitmapService_6B0F6C;
/** @brief READANIM.images service, acquired at Startup. */
extern struct insane_readanim_vtable *pageres_ReadAnimService_6B0F74;
/** @brief LecShare API, cached at Init. */
extern struct lec_share              *pageres_Share_6B0F70;
/** @brief Module config parameter, cached at Init. */
extern void                          *pageres_Config_6B0F7C;
/** @brief The built-in PRes font sheet opened at Startup (NULL handle in the slots). */
extern struct pageres_handle         *pageres_Handle_6B0F80;

/* ParseFrame scan cursor + background colour (not reentrant). */
extern unsigned int pageres_ScanX_6B0F78;   /**< Current scan X. */
extern unsigned int pageres_ScanY_6B0F64;   /**< Current scan Y. */
extern unsigned int pageres_BgColor_6B0F68; /**< Background colour (pixel 0,0). */

/**
 * @brief The built-in PRes font sheet blob (0x62DF68, pageres_fontdata.c).
 *
 * Not stored in the repository: the application fills it at start from the player's game executable, or with a
 * placeholder sheet (exedata library), before pageres_Startup_50AB77 runs.
 */
extern unsigned char PRES_62DF68[18435];

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Module Init: caches share/param and registers LECMODULE=insane_pageres and
 *        ANIMRES=insane_page.
 * @param share LecShare API.
 * @param param Module config forwarded to GetService.
 * @return Always 0.
 */
int __cdecl pageres_InitPageresModule_50AB10(struct lec_share *share, void *param);

/**
 * @brief Module Shutdown: unregisters ANIMRES=insane_page and LECMODULE=insane_pageres.
 * @return Result of the last UnregisterService.
 */
int __cdecl pageres_Shutdown_50AB51(void);

/**
 * @brief Module Startup: acquires READANIM.images, BITMAP.storage and MEMORY.workspace, then opens
 *        PRES_62DF68 into pageres_Handle_6B0F80.
 * @return Result of pageres_Open_50AC88, or -1 (after a log line) when a service is missing.
 */
int __cdecl pageres_Startup_50AB77(void);

/**
 * @brief Module Cleanup: releases the three services and closes the default handle (faults when Startup
 *        did not open it, see pageres_Close_50B105).
 */
void __cdecl pageres_Cleanup_50AC3F(void);

/**
 * @brief ANIMRES Open: opens a sprite sheet and slices it into frame rectangles.
 * @param outHandle Receives the new @ref pageres_handle.
 * @param filename Image path, or an inline PRes blob.
 * @return 0 on success, the READANIM/BITMAP error code, or -1 when the Alloc fails.
 * @details A @p filename equal to "PRes" (strcmp, so the 4-byte magic of an inline blob) goes to
 *          pageres_OpenPres_50AF0F; anything else is read through READANIM.images.
 *
 * Original: Pageres.c
 */
int __cdecl pageres_Open_50AC88(void **outHandle, char *filename);

/**
 * @brief Opens an inline PRes blob (big-endian header, palette at +0x22, RLE pixels at +0x422).
 * @param outHandle Receives the new page resource.
 * @param presData PRes blob.
 * @return 0 on success, the BITMAP Create error, or -1 when the Alloc fails.
 * @details Only @c palette is filled; @c palette2 stays uninitialised.
 *
 * Original: Pageres.c
 */
int __cdecl pageres_OpenPres_50AF0F(struct pageres_handle **outHandle, struct pres_header *presData);

/**
 * @brief ANIMRES Close: frees the sheet bitmap and the page resource, then clears *handlePtr.
 * @param handlePtr Resource to close (a @c pageres_handle **).
 * @details (*handlePtr)->bitmap is read before *handlePtr is checked for NULL.
 *
 * Original: Pageres.c
 */
void __cdecl pageres_Close_50B105(void **handlePtr);

/**
 * @brief ANIMRES Render: draws one frame at (dstX, dstY).
 * @param handle Page resource; NULL = pageres_Handle_6B0F80.
 * @param dstBitmap Destination bitmap.
 * @param clipRect Optional clip rectangle (intersected with the frame rect).
 * @param dstX Destination X.
 * @param dstY Destination Y.
 * @param colorKey Bits 31..24 = alpha for a non-paletted destination; passed whole as the stencil
 *       colour of the masked blit.
 * @param bgColor Not read.
 * @param frameIndex Frame to draw.
 * @param blitMode Bit 1 = masked blit (palette), else bit 0 = opaque blit (palette), else alpha
 *       composite (palette2).
 * @param srcCharPtr Not read (the link text hook reads it).
 * @return 0, -1 when there is no resource, -105 when @p frameIndex is out of range.
 */
int __cdecl pageres_Render_50B15E(void *handle, struct insane_bitmap *dstBitmap,
                                  struct rect_xywh *clipRect, int dstX, int dstY,
                                  unsigned int colorKey, int bgColor, int frameIndex,
                                  int blitMode, char *srcCharPtr);

/**
 * @brief ANIMRES GetTotalFrames: number of frames.
 * @param handle Page resource; NULL = built-in PRes font.
 * @return frameCount, or 0 without a resource.
 */
int __cdecl pageres_GetTotalFrames_50B333(void *handle);

/**
 * @brief ANIMRES GetFrameCount: playback frame count of a still sheet.
 * @param handle Page resource; resolved against the default but not used.
 * @return 0.
 */
int __cdecl pageres_GetFrameCount_50B355(void *handle);

/**
 * @brief ANIMRES GetCurrentFrame: current playback frame of a still sheet.
 * @param handle Page resource; resolved against the default but not used.
 * @return 0.
 */
int __cdecl pageres_GetCurrentFrame_50B374(void *handle);

/**
 * @brief ANIMRES GetFrameWidth: width of a frame.
 * @param handle Page resource; NULL = built-in PRes font.
 * @param frameIndex Frame (not checked).
 * @return Width, or 1 without a resource.
 */
int __cdecl pageres_GetFrameWidth_50B393(void *handle, int frameIndex);

/**
 * @brief ANIMRES GetFrameHeight: height of a frame.
 * @param handle Page resource; NULL = built-in PRes font.
 * @param frameIndex Frame (not checked).
 * @return Height, or 1 without a resource.
 */
int __cdecl pageres_GetFrameHeight_50B3C3(void *handle, int frameIndex);

/**
 * @brief Finds the next frame rectangle in a sprite sheet whose frames are separated by the background
 *        colour.
 * @param sheet Sheet bitmap.
 * @param frameIndex 0 = restart at (1,1) and take the background colour from pixel (0,0); otherwise
 *       advance from the previous frame.
 * @param outRect Receives {x, y, width, height}; may be NULL.
 * @return 0 = frame found, -1 = ran past the bottom of the sheet, -2 = no frame at the scan position.
 * @details Scan state lives in pageres_ScanX_6B0F78 / pageres_ScanY_6B0F64 / pageres_BgColor_6B0F68
 *          (not reentrant). Coordinates are compared unsigned against the sheet size.
 *
 * Original: Pageres.c
 */
int __cdecl pageres_ParseFrame_50B3F3(struct insane_bitmap *sheet, int frameIndex,
                                      struct rect_xywh *outRect);

/**
 * @brief Reads one pixel: the palette index for colorModel 0, otherwise ARGB32 via
 *        bitmap_ConvertToARGB32_52F874.
 * @param bitmap Source bitmap.
 * @param x X; outside of the bitmap is background.
 * @param y Y; outside of the bitmap is background.
 * @return Pixel value, @ref pageres_BgColor_6B0F68 outside of the bitmap.
 *
 * Original: Pageres.c
 */
unsigned int __cdecl pageres_GetPixel_50B6A9(struct insane_bitmap *bitmap, int x, int y);

#ifdef __cplusplus
}
#endif
