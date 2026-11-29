#pragma once

/**
 * @file bitmap.h
 * @brief INSANE Bitmap module -- pixel-format-agnostic in-memory bitmap
 *        container plus the median-cut palette quantiser used to build
 *        palette-to-RGB range lookup tables.
 *
 * The module registers two LecShare services:
 *   - @c LECMODULE=insane_bitmap -- lifecycle vtable.
 *   - @c BITMAP=insane           -- 3-slot @ref insane_bitmap_vtable
 *                                   that game code uses to Create /
 *                                   CreateEx / Free @ref insane_bitmap
 *                                   instances.
 *
 * Depends on @c MEMORY.workspace at @c Startup time; if that service is
 * missing the module refuses to initialise. Optionally resolves
 * @c VIDEO.getbm -- when present, @c Create(format=-1) inherits the
 * screen's pixel layout from the returned framebuffer descriptor.
 *
 * Namespace prefix: bitmap_ (functions living in the BITMAP
 * translation units) and @c insane_ (for @c bitmap_InitBitmapModule_50D1D0,
 * which physically lives in @c INSANE.C in the original).
 *
 * Original source file: BITMAP.C (inside the insane library)
 */

#include "insane/memory.h"
#include "lecshare/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Types                                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Slot at +0x24 of @ref insane_bitmap: the red channel width of a
 *        true-colour bitmap, or the palette of an indexed one.
 */
union insane_bitmap_rSlot {
    int                    rBits;    /**< colorModel 1..7: bits of the red channel. */
    struct hal_color_rgba *palette;  /**< colorModel 0: palette, 4 bytes per entry. */
};

/**
 * @brief Slot at +0x28 of @ref insane_bitmap: the green channel width of a
 *        true-colour bitmap, or the palette size of an indexed one.
 */
union insane_bitmap_gSlot {
    int gBits;           /**< colorModel 1..7: bits of the green channel. */
    int paletteEntries;  /**< colorModel 0: number of palette entries. */
};

/**
 * @brief 84-byte bitmap descriptor.
 *
 * Layout is binary-significant. Field offsets are verified by
 * @c _Static_assert in @c insane_bitmap_internal.h; do not reorder.
 *
 * From +0x24 the descriptor holds the pixel-format block that
 * @ref insane_bitmap_format describes (12 ints); for an indexed bitmap
 * (colorModel 0) the first two ints are the palette pointer and the number of
 * palette entries instead of the red and green widths.
 *
 * @c field_18 and @c field_1C are always zeroed by @ref bitmap_Create_50D2C7
 * and @ref bitmap_CreateEx_50D91D; no reader has been found.
 */
struct insane_bitmap {
    void *pixels;           /**< +0x00 Pixel data pointer. */
    int   width;            /**< +0x04 Width in pixels. */
    int   height;           /**< +0x08 Height in pixels. */
    int   bytesPerPixel;    /**< +0x0C 1/2/3/4. */
    int   bitsPerPixel;     /**< +0x10 8/15/16/24/32. */
    int   stride;           /**< +0x14 Row stride (bytes). */
    int   field_18;         /**< +0x18 Zeroed by Create/CreateEx. */
    int   field_1C;         /**< +0x1C Zeroed by Create/CreateEx. */
    int   colorModel;       /**< +0x20 0=indexed, 1=RGB, 2=RGBA, 7=custom. */
    union insane_bitmap_rSlot rSlot;  /**< +0x24 rBits or palette. */
    union insane_bitmap_gSlot gSlot;  /**< +0x28 gBits or paletteEntries. */
    int   bBits;            /**< +0x2C */
    int   rShift;           /**< +0x30 */
    int   gShift;           /**< +0x34 */
    int   bShift;           /**< +0x38 */
    int   rLoss;            /**< +0x3C */
    int   gLoss;            /**< +0x40 */
    int   bLoss;            /**< +0x44 */
    int   aBits;            /**< +0x48 */
    int   aShift;           /**< +0x4C */
    int   aLoss;            /**< +0x50 */
};

/**
 * @brief Standard pixel formats accepted by @ref bitmap_Create_50D2C7.
 *
 * Original: bitmap_pixel_format. The names describe the bit layout from the
 * most significant bit down (RGB = red in the high bits); BGR variants have
 * red and blue swapped.
 */
enum bitmap_pixel_format {
    BITMAP_FMT_SCREEN   = -1,   /**< Copy the layout of the VIDEO screen bitmap. */
    BITMAP_FMT_PAL8     = 0,    /**< 8-bit indexed, no palette. */
    BITMAP_FMT_PAL8_256 = 1,    /**< 8-bit indexed, room for 256 palette entries. */
    BITMAP_FMT_RGB555   = 2,
    BITMAP_FMT_RGB565   = 3,
    BITMAP_FMT_RGB888   = 4,
    BITMAP_FMT_ARGB1555 = 5,
    BITMAP_FMT_ARGB8888 = 6,
    BITMAP_FMT_BGR555   = 7,
    BITMAP_FMT_BGR565   = 8,
    BITMAP_FMT_BGR888   = 9,
    BITMAP_FMT_ABGR1555 = 10,
    BITMAP_FMT_ABGR8888 = 11,   /**< The binary sets the blue shift to 8, like green. */
    BITMAP_FMT_RGBA8888 = 12
};

/**
 * @brief Pixel-format description passed to @ref bitmap_CreateEx_50D91D: the
 *        12 ints that follow @c colorModel in @ref insane_bitmap.
 *
 * Original: insane_bitmap_format (48 bytes). For an indexed bitmap only
 * @c gBits is read, as the palette entry count.
 */
struct insane_bitmap_format {
    int rBits;
    int gBits;
    int bBits;
    int rShift;
    int gShift;
    int bShift;
    int rLoss;
    int gLoss;
    int bLoss;
    int aBits;
    int aShift;
    int aLoss;
};
_Static_assert(sizeof(struct insane_bitmap_format) == 0x30, "insane_bitmap_format must be 48 bytes");
_Static_assert(sizeof(struct insane_bitmap_format) ==
               offsetof(struct insane_bitmap, aLoss) + sizeof(int) - offsetof(struct insane_bitmap, rSlot),
               "insane_bitmap_format must cover rSlot..aLoss of insane_bitmap");

/**
 * @brief 3-slot service vtable exposed via @c BITMAP=insane.
 *
 * Slot order is binary-significant.
 */
struct insane_bitmap_vtable {
    int (__cdecl *Create_50D2C7)(struct insane_bitmap **outHandle, int width, int height,
                                 enum bitmap_pixel_format format);
    int (__cdecl *CreateEx_50D91D)(struct insane_bitmap **outHandle, int width, int height,
                                   int colorModel, int bytesPerPixel, int bitsPerPixel,
                                   const struct insane_bitmap_format *formatDesc);
    int (__cdecl *Free_50DAE8)(struct insane_bitmap **handlePtr);
};

/**
 * @brief VIDEO.getbm service vtable.
 *
 * Registered by the VIDEO module (milestone 6, rogue.lib) and consumed
 * by BITMAP for the @c Create(format=-1) path. Slot 0 is not referenced
 * by BITMAP; the VIDEO port may extend or refine this layout when it
 * lands.
 *
 * Original type: video_getbm_vtable (from the decompiler type library).
 */
struct video_getbm_vtable {
    void                  *slot0;                                     /**< +0x00 Unknown. */
    struct insane_bitmap *(__cdecl *GetScreenBitmap)(void);           /**< +0x04 Returns a pointer to the screen framebuffer descriptor. */
};

/* ------------------------------------------------------------------ */
/*  Global vtables (defined in insane_bitmap.c)                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Lifecycle vtable registered under @c LECMODULE=insane_bitmap.
 *
 * Original: bitmap_ModuleVtable (bitmap.c @ 0x632AC0).
 */
extern struct lec_module_vtable bitmap_ModuleVtable_632AC0;

/**
 * @brief Service vtable registered under @c BITMAP=insane.
 *
 * Original: bitmap_BitmapVtable (bitmap.c @ 0x632AD0).
 */
extern struct insane_bitmap_vtable bitmap_BitmapVtable_632AD0;

/* ------------------------------------------------------------------ */
/*  Public state consumed by higher-level modules (animation,          */
/*  graphics). Toggled externally to accelerate palette lookups.       */
/* ------------------------------------------------------------------ */

struct hal_color_rgba;   /* 4-byte palette entry; defined inside the insane library */

/**
 * @brief One entry of the colour-range table: the inclusive RGB box
 *        @c min..max and the palette index returned for colours inside it.
 *
 * Original: bitmap_ColorRange (8 bytes).
 */
struct bitmap_ColorRange {
    unsigned char min[3];   /**< +0x00 lower bound R/G/B. */
    unsigned char index;    /**< +0x03 palette index. */
    unsigned char max[3];   /**< +0x04 upper bound R/G/B (inclusive). */
    unsigned char count;    /**< +0x07 number of entries, as a byte (256 is stored as 0). */
};
_Static_assert(sizeof(struct bitmap_ColorRange) == 8, "bitmap_ColorRange must be 8 bytes");

/**
 * @brief Optional RGB->palette-index lookup table (256 entries).
 *
 * When non-NULL, @ref bitmap_FindNearestColor_50163C searches this table
 * instead of the palette. Callers build it with
 * @ref bitmap_BuildColorRangeLUT_51C842, assign it here for the duration of
 * a batch operation, then reset it to NULL.
 *
 * Original: bitmap_ColorRangeLUT (bitmap.c @ 0x6A5F60).
 */
extern struct bitmap_ColorRange *bitmap_ColorRangeLUT_6A5F60;

/* ------------------------------------------------------------------ */
/*  Public API                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Module entry point: row of lec_ModuleInitTable_60D450 (parameter 0), also stored in the
 *        lifecycle vtable Init slot, which LecShare never calls.
 * @param share LecShare dispatch table.
 * @param param Init-table parameter (0).
 * @return 0.
 * @details Keeps the LecShare pointer and the parameter (the fallback configuration of the Startup
 *          lookups) and registers LECMODULE=insane_bitmap and BITMAP=insane.
 */
int __cdecl bitmap_InitBitmapModule_50D1D0(struct lec_share *share, void *param);

/**
 * @brief Module Shutdown: unregisters BITMAP=insane, then LECMODULE=insane_bitmap.
 * @return Result of the second UnregisterService call.
 */
int bitmap_Shutdown_50D211(void);

/**
 * @brief Module Startup: acquires MEMORY.workspace (required) and VIDEO.getbm (optional).
 * @return 0 on success, -1 if MEMORY is unavailable.
 * @details Both lookups run before the result is checked. When MEMORY is missing the message "Video
 *          Module: Cannot allocate memory services." is logged (the text names the wrong module) and -1
 *          is returned; a VIDEO service acquired by then is not released on that path.
 */
int bitmap_Startup_50D237(void);

/**
 * @brief Module Cleanup: releases the MEMORY service and, when it was acquired, the VIDEO service.
 * @return Result of the last ReleaseService call.
 * @details The pointers are not cleared.
 */
int bitmap_Cleanup_50D295(void);

/**
 * @brief Creates a bitmap of a standard pixel format (vtable slot 0).
 * @param outHandle Receives the new bitmap handle; not written on failure.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @param format Pixel format (see above).
 * @return 0 on success, -1 for an unsupported format, -101 when the allocation fails.
 * @details One block is allocated from the MEMORY service (line 200 of Bitmap.c): 8 reserved bytes, the
 *          84-byte insane_bitmap at block + 8, then the pixels at block + 92 (so the total is
 *          bytesPerPixel * height * width + 92 bytes, plus 4 bytes per palette entry for format 1). The
 *          handle stored in *outHandle points at the insane_bitmap; bitmap_Free_50DAE8 gets the block
 *          back with handle - 8. stride = bytesPerPixel * width. Fields +0x18 and +0x1C are set to 0.
 */
int __cdecl bitmap_Create_50D2C7(struct insane_bitmap **outHandle, int width, int height,
                                  enum bitmap_pixel_format format);

/**
 * @brief Creates a bitmap from an explicit pixel-format description (vtable slot 1).
 * @param outHandle Receives the new bitmap handle; not written on failure.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @param colorModel Colour model stored in the bitmap (see above).
 * @param bytesPerPixel Bytes per pixel.
 * @param bitsPerPixel Bits per pixel.
 * @param formatDesc Format description; read according to colorModel.
 * @return 0 on success, -101 when the allocation fails.
 * @details Same block layout as bitmap_Create_50D2C7 (allocation at line 354 of Bitmap.c, handle at
 *          block + 8, pixels at block + 92, stride = bytesPerPixel * width; fields +0x18 and +0x1C set
 *          to 0). The allocation also reserves 4 bytes per palette entry, the count being
 *          formatDesc->gBits for an indexed bitmap (colorModel 0) and 0 otherwise.
 */
int __cdecl bitmap_CreateEx_50D91D(struct insane_bitmap **outHandle, int width, int height,
                                    int colorModel, int bytesPerPixel, int bitsPerPixel,
                                    const struct insane_bitmap_format *formatDesc);

/**
 * @brief Frees a bitmap created by bitmap_Create_50D2C7 or bitmap_CreateEx_50D91D and clears the
 *        caller's handle (vtable slot 2).
 * @param handlePtr Address of the handle; set to NULL on return.
 * @return Result of the free call, or the block address when the free was skipped (callers ignore it).
 * @details The block starts 8 bytes before the handle; it is released through the MEMORY service (line
 *          446 of Bitmap.c). The skip test compares the handle with 8 (the handle of a failed
 *          allocation would be 0 + 8), so a NULL handle is not skipped: the service is called with
 *          block address -8.
 */
int __cdecl bitmap_Free_50DAE8(struct insane_bitmap **handlePtr);

/**
 * @brief Find the palette index closest to an RGB colour.
 * @param palette Palette of 4-byte entries (red, green, blue, alpha).
 * @param paletteOffset First palette entry to consider.
 * @param paletteSize Number of entries to consider.
 * @param r Red component (0..255).
 * @param g Green component (0..255).
 * @param b Blue component (0..255).
 * @return Palette index.
 * @details When @ref bitmap_ColorRangeLUT_6A5F60 is non-NULL the answer comes from @ref
 *          bitmap_LookupColorRange_51CA71 over 256 ranges and palette, paletteOffset and paletteSize
 *          are ignored. Otherwise the call goes to @ref bitmap_FindNearestColorBrute_51C400, which
 *          calls back into this function, so the two recurse into each other without end.
 */
int __cdecl bitmap_FindNearestColor_50163C(const struct hal_color_rgba *palette, int paletteOffset,
                                           int paletteSize, int r, int g, int b);

/**
 * @brief Palette search entry that only forwards its arguments to @ref bitmap_FindNearestColor_50163C
 *        (the binary has no search loop here).
 * @param palette Palette of 4-byte entries (red, green, blue, alpha).
 * @param paletteOffset First palette entry to consider.
 * @param paletteSize Number of entries to consider.
 * @param r Red component (0..255).
 * @param g Green component (0..255).
 * @param b Blue component (0..255).
 * @return Result of @ref bitmap_FindNearestColor_50163C.
 * @details See there for the endless recursion without a range table.
 *
 * Original: bitmap.c
 */
int __cdecl bitmap_FindNearestColorBrute_51C400(const struct hal_color_rgba *palette, int paletteOffset,
                                                int paletteSize, int r, int g, int b);

/**
 * @brief Search the colour-range table for the first entry whose box contains an RGB colour (bounds
 *        inclusive).
 * @param lut Table of @p count entries.
 * @param count Number of entries to scan.
 * @param r Red component.
 * @param g Green component.
 * @param b Blue component.
 * @return Palette index of the first matching entry, or 0.
 *
 * Original: bitmap.c
 */
int __cdecl bitmap_LookupColorRange_51CA71(const struct bitmap_ColorRange *lut, int count,
                                           unsigned char r, unsigned char g, unsigned char b);

/**
 * @brief Median-cut quantiser: split an array of RGB colours into @p bucketCount boxes and report one
 *        representative colour per box.
 * @param pixels Array of @p pixelCount 4-byte colours (red, green, blue, unused).
 * @param weights Weight of each colour; 0 excludes a colour.
 * @param pixelCount Number of colours.
 * @param bucketCount Number of boxes wanted.
 * @param outPalette Optional output: representative colour of each box (alpha byte not written). NULL
 *       skips.
 * @param outWeightSums Optional output: weight total of each box. NULL skips.
 * @details Works in the module scratch array @c bitmap_ColorBuckets_6B4988 (256 boxes, so @p
 *          bucketCount must not exceed 256). Box 0 spans the whole cube; while fewer than @p
 *          bucketCount boxes exist the box with the largest squared error is split; the boxes are then
 *          bubble-sorted by the intensity 3 * r + 5 * g + 2 * b of their representative colour.
 */
void __cdecl bitmap_SubdivideColorSpace_51C61D(const struct hal_color_rgba *pixels, int *weights,
                                               int pixelCount, int bucketCount,
                                               struct hal_color_rgba *outPalette,
                                               int *outWeightSums);

/**
 * @brief Build the colour-range table: for each of @p count median-cut boxes of a palette, one 8-byte
 *        entry with the box bounds and a palette index inside the box.
 * @param lut Output: @p count entries, allocated by the caller.
 * @param palette Palette of 4-byte entries (red, green, blue, alpha).
 * @param offset First palette entry.
 * @param count Number of palette entries (also the number of boxes).
 * @return 0.
 * @details Runs @ref bitmap_SubdivideColorSpace_51C61D over palette[offset .. offset + count) with
 *          every colour weighted 10 (the weight array has 1024 entries, so @p count must not exceed
 *          1024, nor 256 because of the box array). The index of a box is offset + the first palette
 *          entry of the range inside the box, and is left untouched when no entry falls inside. The
 *          upper bound is stored minus 1 (inclusive) and the count as one byte.
 */
int __cdecl bitmap_BuildColorRangeLUT_51C842(struct bitmap_ColorRange *lut,
                                             const struct hal_color_rgba *palette,
                                             int offset, int count);

/* ------------------------------------------------------------------ */
/*  Drawing primitives (4.4b)                                           */
/* ------------------------------------------------------------------ */

/* struct rect_xywh and the rect_* helpers live in the rect library. */
#include "rect/rect.h"

/**
 * @brief Fills the whole bitmap with one colour.
 * @param bitmap Bitmap to fill.
 * @param color Fill colour, a full 32-bit stack slot: its low byte is the palette index for an indexed
 *       bitmap; otherwise &color is handed to bitmap_ConvertFromARGB32_53000E, which reads all 4 bytes
 *       as ARGB32.
 * @return Not meaningful (callers ignore it).
 * @details Does nothing when bitmap->stride is not positive. An indexed bitmap (colorModel 0) is filled with
 *          the low byte of color via memset; others are filled as one scanline of width * height pixels, so the
 *          rows must be contiguous (stride equal to width * bytesPerPixel).
 *
 * Original: BITMAP.C
 */
char *__cdecl bitmap_Fill_52EDE0(struct insane_bitmap *bitmap, unsigned int color);

/**
 * @brief Fills a rectangle with one colour, clipped.
 * @param bitmap Destination bitmap.
 * @param clipRect Clip rectangle, or NULL for the whole bitmap.
 * @param x Left edge.
 * @param y Top edge.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @param argbColor Fill colour: ARGB32 for a direct-colour bitmap (converted in place from the argument
 *       slot), the low byte is the palette index for an indexed bitmap.
 * @return Not meaningful (callers ignore it).
 * @details The rectangle is clipped to clipRect or, when that is NULL, to the bitmap. Nothing is done
 *          when the clipped width or height is not positive. For an indexed bitmap the low byte of
 *          argbColor is the palette index, otherwise argbColor is converted with
 *          bitmap_ConvertFromARGB32_53000E. Each row is written by bitmap_FillScanline_533AE0.
 */
int __cdecl bitmap_FillRect_530830(struct insane_bitmap *bitmap,
                                    struct rect_xywh *clipRect,
                                    int x, int y, int width, int height, unsigned int argbColor);

/**
 * @brief Draws a line of any pixel size, clipped.
 * @param bitmap Destination bitmap.
 * @param clipRect Clip rectangle, or NULL for the whole bitmap.
 * @param x1 Start X.
 * @param y1 Start Y.
 * @param x2 End X.
 * @param y2 End Y.
 * @param argbColor Line colour: ARGB32 for a direct-colour bitmap (converted in place from the argument
 *       slot), the low byte is the palette index for an indexed bitmap; passed on unchanged to the
 *       horizontal / vertical line routines.
 * @return Not meaningful (callers ignore it).
 */
int __cdecl bitmap_DrawLine_5309E0(struct insane_bitmap *bitmap,
                                   struct rect_xywh *clipRect,
                                   int x1, int y1, int x2, int y2, unsigned int argbColor);

/**
 * @brief Draws a horizontal line, clipped.
 * @param bitmap Destination bitmap.
 * @param clipRect Clip rectangle, or NULL for the whole bitmap.
 * @param x Left end.
 * @param y Row.
 * @param width Length in pixels.
 * @param color Colour: 32-bit value (bytes red, green, blue, alpha, low byte first), or the palette
 *       index in the low byte for an indexed bitmap.
 * @return Not meaningful (callers ignore it).
 * @details The line covers x .. x + width - 1 on row y, clipped to clipRect or, when that is NULL, to
 *          the bitmap. Nothing is drawn when the clipped width is not positive or the row is outside.
 *          For an indexed bitmap (colorModel 0) the low byte of color is the palette index; otherwise
 *          color is converted to the bitmap's pixel format with bitmap_ConvertFromARGB32_53000E. The
 *          row is written by bitmap_FillScanline_533AE0.
 *
 * Original: bitmap.c
 */
char *__cdecl bitmap_DrawHLine_531BEE(struct insane_bitmap *bitmap,
                                      struct rect_xywh *clipRect,
                                      int x, int y, int width, int color);

/**
 * @brief Draws a vertical line, clipped.
 * @param bitmap Destination bitmap.
 * @param clipRect Clip rectangle, or NULL for the whole bitmap.
 * @param x Column.
 * @param y Top end.
 * @param height Length in pixels.
 * @param color Colour (see bitmap_DrawHLine_531BEE).
 * @return Not meaningful (callers ignore it).
 * @details The line covers y .. y + height - 1 in column x, clipped to clipRect or, when that is NULL,
 *          to the bitmap. Colour handling as in bitmap_DrawHLine_531BEE. The column is written pixel by
 *          pixel for 1, 2, 3 (a word plus a byte) or 4 bytes per pixel, stepping by bitmap->stride;
 *          other pixel sizes draw nothing.
 *
 * Original: bitmap.c
 */
int *__cdecl bitmap_DrawVLine_531D2C(struct insane_bitmap *bitmap,
                                     struct rect_xywh *clipRect,
                                     int x, int y, int height, int color);

/**
 * @brief Draws the outline of a rectangle: the top edge, the left edge, the right edge (column x +
 *        width - 1) and the bottom edge (row y + height - 1), each clipped.
 * @param bitmap Destination bitmap.
 * @param clipRect Clip rectangle, or NULL for the whole bitmap.
 * @param x Left edge.
 * @param y Top edge.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @param color Colour (see bitmap_DrawHLine_531BEE).
 * @return Result of the last line call (not meaningful).
 */
char *__cdecl bitmap_DrawRect_531F90(struct insane_bitmap *bitmap,
                                     struct rect_xywh *clipRect,
                                     int x, int y, int width, int height, int color);

/**
 * @brief Fills a rectangle with a colour blended over the existing pixels.
 * @param bitmap Destination bitmap.
 * @param clipRect Clip rectangle, or NULL for the whole bitmap.
 * @param x Left edge.
 * @param y Top edge.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @param color Fill colour (red, green, blue, alpha bytes), or the palette index.
 * @param alpha Blend factor: 0 transparent .. 255 opaque.
 * @return 0 or the converter's non-zero result; otherwise not meaningful.
 */
char *__cdecl bitmap_AlphaFillRect_532030(struct insane_bitmap *bitmap,
                                          struct rect_xywh *clipRect,
                                          int x, int y, int width, int height,
                                          int color, int alpha);

/**
 * @brief Draws a filled ellipse inscribed in a bounding box.
 * @param bitmap Destination bitmap.
 * @param clipRect Clip rectangle, or NULL for the whole bitmap.
 * @param x1 X of one corner of the bounding box.
 * @param y1 Y of that corner.
 * @param x2 X of the opposite corner.
 * @param y2 Y of the opposite corner.
 * @param color Colour (see bitmap_DrawHLine_531BEE).
 * @return Not meaningful.
 * @details (x1, y1) and (x2, y2) are opposite corners in any order. The centre is ((x1 + x2) / 2, (y1 +
 *          y2) / 2); when a side has an odd length the centre is the pair of pixels (floor and
 *          ceiling), and rx = |x1 - x2| / 2, ry = |y1 - y2| / 2. Midpoint ellipse algorithm, filling
 *          with lines: while the slope is shallow pairs of vertical lines at cx - x and cx + x are
 *          drawn (bitmap_DrawVLine_531D2C), then pairs of horizontal lines at cy - y and cy + y
 *          (bitmap_DrawHLine_531BEE).
 */
int __cdecl bitmap_DrawCircle_5323B0(struct insane_bitmap *bitmap,
                                     struct rect_xywh *clipRect,
                                     int x1, int y1, int x2, int y2, int color);

/**
 * @brief Writes one pixel value into width consecutive pixels of a row.
 * @param dst First pixel of the row.
 * @param bitmap Bitmap whose bytesPerPixel gives the pixel size.
 * @param width Number of pixels to write.
 * @param pixel One pixel value of bytesPerPixel bytes.
 * @return Not meaningful: the start of the row after a memset, the end of the row after a copy loop, or
 *         a leftover comparison value.
 * @details Switches on bitmap->bytesPerPixel (1 to 4; other sizes do nothing). When all bytes of the
 *          pixel are equal the row is filled with memset, otherwise the value is copied pixel by pixel
 *          (a word, three bytes, or a dword).
 *
 * Original: bitmap.c
 */
char *__cdecl bitmap_FillScanline_533AE0(char *dst, struct insane_bitmap *bitmap,
                                         int width, char *pixel);

/**
 * @brief Draws a raised or sunken box: a fill, then highlight edges on the top and left and shadow
 *        edges on the right and bottom.
 * @param bitmap Destination bitmap.
 * @param clipRect Clip rectangle, or NULL for the whole bitmap.
 * @param x Left edge.
 * @param y Top edge.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @param highlight Colour of the top and left edges.
 * @param fill Fill colour.
 * @param shadow Colour of the right and bottom edges.
 * @return Result of the last line call (not meaningful).
 * @details Fills the rectangle with fill (bitmap_FillRect_530830), then draws the top edge and the left
 *          edge with highlight, the right edge (column x + width - 1) and the bottom edge (row y +
 *          height - 1) with shadow. The colours are 16-bit values.
 */
char *__cdecl bitmap_DrawRect3D_5B8D30(struct insane_bitmap *bitmap,
                                       struct rect_xywh *clipRect,
                                       int x, int y, int width, int height,
                                       short highlight, short fill, short shadow);

/**
 * @brief XORs a byte value into every pixel of a rectangle of an 8-bit bitmap.
 * @param bitmap Destination bitmap (8 bits per pixel).
 * @param clipRect Clip rectangle, or NULL for the whole bitmap.
 * @param x Left edge.
 * @param y Top edge.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @param xorValue Value XORed into each pixel.
 * @return Not meaningful (callers ignore it).
 */
int *__cdecl bitmap_XorRect_5B8DF0(struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                   int x, int y, int width, int height, char xorValue);

/**
 * @brief XORs a byte value into the outline of a rectangle of an 8-bit bitmap.
 * @param bitmap Destination bitmap (8 bits per pixel).
 * @param clipRect Clip rectangle, or NULL for the whole bitmap.
 * @param x Left edge.
 * @param y Top edge.
 * @param width Width in pixels.
 * @param height Height in pixels.
 * @param xorValue Value XORed into each pixel.
 * @return Not meaningful (callers ignore it).
 * @details Top edge from x + 1 over width - 2 pixels (when width > 2), left edge over the full height,
 *          right edge at column x + width - 1 (when width > 0), bottom edge from x + 1 over width - 2
 *          pixels at row y + height - 1 (when width > 2). The corner pixels belong to the vertical
 *          edges, so each is XORed once.
 */
int *__cdecl bitmap_XorRectOutline_5B8F90(struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                          int x, int y, int width, int height, char xorValue);

/**
 * @brief Fills a rectangle with a repeating pattern of patternW by patternH bytes, drawing one clipped
 *        row at a time.
 * @param bitmap Destination bitmap (8 bits per pixel).
 * @param clipRect Clip rectangle, or NULL for the whole bitmap.
 * @param x Left edge.
 * @param y Top edge.
 * @param width Width in pixels.
 * @param height Height in rows.
 * @param pattern patternW * patternH palette indices, row by row.
 * @param patternW Pattern width in bytes.
 * @param patternH Pattern height in rows.
 * @return Not meaningful (callers ignore it).
 * @details Each of the height rows is drawn with bitmap_DrawPatternLineSolid_5BA440 as a horizontal
 *          line over x .. x + width - 1, using patternW pattern bytes starting at the current pattern
 *          row; the pattern row advances by patternW bytes per screen row and wraps back to the first
 *          after patternH rows. The pattern phase along x restarts at the left end of every row, not at
 *          the clip edge.
 */
int __cdecl bitmap_FillPatternRect_5B90F6(struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                          int x, int y, int width, int height,
                                          unsigned char *pattern, int patternW, int patternH);

/**
 * @brief Draws a line of an 8-bit bitmap with a repeating colour pattern, leaving the pixels whose
 *        pattern byte equals transparentColor untouched.
 * @param bitmap Destination bitmap (8 bits per pixel).
 * @param clipRect Clip rectangle, or NULL for the whole bitmap.
 * @param x1 Start X.
 * @param y1 Start Y.
 * @param x2 End X.
 * @param y2 End Y.
 * @param patternLen Number of pattern bytes.
 * @param pattern Palette indices drawn in turn along the line.
 * @param transparentColor Pattern value that is skipped.
 * @return Not meaningful (callers ignore it).
 */
char __cdecl bitmap_DrawPatternLine_5B9190(struct insane_bitmap *bitmap,
                                           struct rect_xywh *clipRect,
                                           int x1, int y1, int x2, int y2,
                                           int patternLen, unsigned char *pattern,
                                           char transparentColor);

/**
 * @brief XORs a byte value into a horizontal run of an 8-bit bitmap, clipped.
 * @param bitmap Destination bitmap (8 bits per pixel).
 * @param clipRect Clip rectangle, or NULL for the whole bitmap.
 * @param x Left end.
 * @param y Row.
 * @param width Length in pixels.
 * @param xorValue Value XORed into each pixel.
 * @return Not meaningful (callers ignore it).
 * @details The run covers x .. x + width - 1 on row y, clipped to clipRect or to the bitmap. Pixels are
 *          addressed with bitmap->width as the stride.
 *
 * Original: bitmap.c
 */
int *__cdecl bitmap_XorHLine_5BA223(struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                    int x, int y, int width, char xorValue);

/**
 * @brief XORs a byte value into a vertical run of an 8-bit bitmap, clipped.
 * @param bitmap Destination bitmap (8 bits per pixel).
 * @param clipRect Clip rectangle, or NULL for the whole bitmap.
 * @param x Column.
 * @param y Top end.
 * @param height Length in pixels.
 * @param xorValue Value XORed into each pixel.
 * @return Not meaningful (callers ignore it).
 * @details The run covers y .. y + height - 1 in column x, clipped to clipRect or to the bitmap. Rows
 *          are addressed with bitmap->width as the stride.
 *
 * Original: bitmap.c
 */
int *__cdecl bitmap_XorVLine_5BA32D(struct insane_bitmap *bitmap, struct rect_xywh *clipRect,
                                    int x, int y, int height, char xorValue);

/**
 * @brief Draws a line of an 8-bit bitmap with a repeating colour pattern.
 * @param bitmap Destination bitmap (8 bits per pixel).
 * @param clipRect Clip rectangle, or NULL for the whole bitmap.
 * @param x1 Start X.
 * @param y1 Start Y.
 * @param x2 End X.
 * @param y2 End Y.
 * @param patternLen Number of pattern bytes.
 * @param pattern Palette indices drawn in turn along the line.
 * @return Not meaningful (callers ignore it).
 *
 * Original: bitmap.c
 */
char __cdecl bitmap_DrawPatternLineSolid_5BA440(struct insane_bitmap *bitmap,
                                                struct rect_xywh *clipRect,
                                                int x1, int y1, int x2, int y2,
                                                int patternLen, unsigned char *pattern);

/* ------------------------------------------------------------------ */
/*  Blit / Composite primitives (4.4c)                                  */
/*                                                                      */
/*  DATA-FLOW WARNING: the decompiler's srcBitmap (param 2) / dstBitmap (param 6)   */
/*  parameter names on the blit family (BlitUp / BlitDefault / BlitRow / */
/*  CopyRect) are INVERTED vs the real data flow -- these READ param 6   */
/*  (dstBitmap) and WRITE param 2 (srcBitmap). Names kept for decomp     */
/*  traceability; see insane_bitmap_blit.c header. Do NOT swap them.     */
/* ------------------------------------------------------------------ */

/**
 * @brief Copies a source bitmap onto a destination bitmap, converting the pixel format when needed (no
 *        conversion table given).
 * @param dstBitmap Destination bitmap.
 * @param clipRect Clip rectangle in the destination, or NULL for all of it.
 * @param x Destination column of the source's left edge.
 * @param y Destination row of the source's top edge.
 * @param srcBitmap Source bitmap.
 * @param palette Fallback palette for the conversion table, or NULL.
 * @return Not meaningful (see bitmap_BlitDefault_52EAA7).
 * @details Forwards to bitmap_BlitDefault_52EAA7 with convTable NULL; see there.
 */
struct insane_bitmap *__cdecl bitmap_BlitUp_52EA80(struct insane_bitmap *dstBitmap,
                                                   struct rect_xywh *clipRect,
                                                   int x, int y,
                                                   struct insane_bitmap *srcBitmap,
                                                   unsigned short *palette);

/**
 * @brief Copies a source bitmap onto a destination bitmap at (x, y), clipped, converting the pixel
 *        format when needed.
 * @param dstBitmap Destination bitmap.
 * @param clipRect Clip rectangle in the destination, or NULL for all of it.
 * @param x Destination column of the source's left edge.
 * @param y Destination row of the source's top edge.
 * @param srcBitmap Source bitmap.
 * @param palette Fallback palette for the conversion table, or NULL.
 * @param convTable Conversion table, or NULL to build one for an 8-bit source.
 * @return Not meaningful: the CopyRect result on the copy path, 0 or the BlitRow error on the
 *         converting path, or an empty-area leftover.
 *
 * Original: bitmap.c
 */
struct insane_bitmap *__cdecl bitmap_BlitDefault_52EAA7(struct insane_bitmap *dstBitmap,
                                                        struct rect_xywh *clipRect,
                                                        int x, int y,
                                                        struct insane_bitmap *srcBitmap,
                                                        unsigned short *palette,
                                                        int *convTable);

/**
 * @brief Alpha-blends a source bitmap onto a destination bitmap at (dstX, dstY), clipped.
 * @param dstBitmap Destination bitmap.
 * @param clipRect Clip rectangle in the destination, or NULL for all of it.
 * @param dstX Destination column of the source left edge.
 * @param dstY Destination row of the source top edge.
 * @param srcBitmap Source bitmap.
 * @param palette Fallback palette for an indexed source, or NULL.
 * @param alpha Global blend factor (0 = nothing; indexes bitmap_AlphaLUT_5C27F0).
 * @return Not meaningful: alpha when it is 0, else the guard depth after the call.
 */
int __cdecl bitmap_Composite_52EE70(struct insane_bitmap *dstBitmap,
                                    struct rect_xywh *clipRect,
                                    int dstX, int dstY,
                                    struct insane_bitmap *srcBitmap,
                                    void *palette, unsigned short alpha);

/**
 * @brief Blends rows of a source onto a destination through ARGB32 (also used for 8-bit sources).
 * @param dstPixels First destination pixel.
 * @param dstFormat Destination bitmap (format and stride).
 * @param srcPixels First source pixel.
 * @param srcFormat Source bitmap (format and stride).
 * @param palette Fallback palette for an indexed source, or NULL.
 * @param width Pixels per row.
 * @param height Number of rows.
 * @param globalAlpha Global blend factor (row index into the alpha table).
 * @param depth Guard depth of the caller; selects the scratch offset.
 * @return Not meaningful (callers ignore it).
 *
 * Original: bitmap.c
 */
int __cdecl bitmap_Composite16to16_52F151(unsigned short *dstPixels,
                                          struct insane_bitmap *dstFormat,
                                          unsigned short *srcPixels,
                                          struct insane_bitmap *srcFormat,
                                          void *palette, unsigned int width,
                                          int height, int globalAlpha, int depth);

/**
 * @brief Blends an 8-bit indexed source onto a destination (forwarder).
 * @param dstPixels First destination pixel.
 * @param dstFormat Destination bitmap.
 * @param srcPixels First source pixel.
 * @param srcFormat Source bitmap.
 * @param palette Fallback palette, or NULL.
 * @param width Pixels per row.
 * @param height Number of rows.
 * @param globalAlpha Global blend factor.
 * @param depth Guard depth of the caller.
 * @return See bitmap_Composite16to16_52F151.
 * @details Calls bitmap_Composite16to16_52F151 with the same arguments; the ARGB32 conversion there
 *          expands the indexed source through its palette.
 *
 * Original: bitmap.c
 */
int __cdecl bitmap_Composite8to16_52F432(unsigned short *dstPixels,
                                         struct insane_bitmap *dstFormat,
                                         unsigned short *srcPixels,
                                         struct insane_bitmap *srcFormat,
                                         void *palette, unsigned int width,
                                         int height, int globalAlpha, int depth);

/**
 * @brief Copies an 8-bit indexed source onto an 8-bit indexed destination, skipping transparent pixels.
 * @param dstPixels First destination pixel.
 * @param dstBitmap Destination bitmap (stride).
 * @param srcPixels First source pixel.
 * @param srcBitmap Source bitmap (stride).
 * @param palette RGBA palette, 4 bytes per entry.
 * @param width Pixels per row.
 * @param height Number of rows.
 * @return Not meaningful (callers ignore it).
 * @details A source pixel p is copied only when bit 7 of the alpha byte of its palette entry (palette +
 *          4 * p + 3) is set. No blending.
 *
 * Original: bitmap.c
 */
int __cdecl bitmap_Composite8to8_52F463(char *dstPixels,
                                        struct insane_bitmap *dstBitmap,
                                        char *srcPixels,
                                        struct insane_bitmap *srcBitmap,
                                        void *palette, int width, int height);

/**
 * @brief Builds the 256-entry table that converts an 8-bit indexed source to the pixel format of
 *        dstBitmap.
 * @param srcBitmap Source bitmap; must be indexed with one byte per pixel.
 * @param dstBitmap Destination bitmap; its format selects the table entry size.
 * @param outTable Output: 256 entries of dstBitmap->bytesPerPixel bytes.
 * @param fallbackPalette Palette to use if srcBitmap has none.
 * @return 0 on success, -1 on failure.
 * @details Converts the source palette (the palette slot of srcBitmap, or fallbackPalette when that is
 *          NULL) with bitmap_ConvertFromARGB32_53000E, so entry i holds the destination pixel for
 *          source index i. Fails when srcBitmap is not 8-bit indexed, when dstBitmap is itself indexed,
 *          or when no palette is available.
 *
 * Original: bitmap.c
 */
int __cdecl bitmap_BuildConvTable_52F520(struct insane_bitmap *srcBitmap,
                                         struct insane_bitmap *dstBitmap, void *outTable,
                                         unsigned short *fallbackPalette);

/**
 * @brief Converts and copies one row of pixels from a source format to a destination format.
 * @param srcPixels Source row.
 * @param srcFormat Source bitmap format.
 * @param pixelCount Pixels in the row.
 * @param palette Fallback palette for an indexed source, or NULL.
 * @param dstPixels Destination row.
 * @param dstFormat Destination bitmap format.
 * @param convTable Conversion table from bitmap_BuildConvTable_52F520, or NULL.
 * @return 0 on success, -1 if a conversion fails.
 *
 * Original: bitmap.c
 */
int __cdecl bitmap_BlitRow_52F592(const void *srcPixels,
                                  struct insane_bitmap *srcFormat,
                                  int pixelCount, void *palette,
                                  void *dstPixels, struct insane_bitmap *dstFormat,
                                  void *convTable);

/**
 * @brief Copies a rectangle of bytes row by row from a source to a destination.
 * @param dstPixels Base of the destination pixels.
 * @param srcPixels Base of the source pixels.
 * @param dstX Destination column offset in bytes.
 * @param dstY Destination row.
 * @param srcX Source column offset in bytes.
 * @param srcY Source row.
 * @param width Bytes to copy per row.
 * @param height Number of rows.
 * @param dstStride Destination bytes per row.
 * @param srcStride Source bytes per row.
 * @return Not meaningful (callers ignore it).
 * @details The first row starts at dstPixels + dstX + dstY * dstStride in the destination and at
 *          srcPixels + srcX + srcY * srcStride in the source; each of the height rows copies width
 *          bytes (memcpy, destination first) and both pointers advance by their stride. The offsets and
 *          the width are in bytes, so a caller copying pixels scales them by the pixel size.
 */
char *__cdecl bitmap_CopyRect_5307C0(void *dstPixels, void *srcPixels,
                                     int dstX, int dstY, int srcX, int srcY,
                                     unsigned int width, int height,
                                     int dstStride, int srcStride);

/**
 * @brief Scales a rectangle of an 8-bit bitmap into a rectangle of another 8-bit bitmap by area
 *        averaging.
 * @param dstBitmap Destination bitmap.
 * @param srcBitmap Source bitmap.
 * @param dstX Left edge of the destination rectangle.
 * @param dstY Top edge of the destination rectangle.
 * @param dstWidth Width of the destination rectangle.
 * @param dstHeight Height of the destination rectangle.
 * @param srcX Left edge of the source rectangle.
 * @param srcY Top edge of the source rectangle.
 * @param srcWidth Width of the source rectangle.
 * @param srcHeight Height of the source rectangle.
 * @param palette Palette of 4-byte entries (red, green, blue, alpha).
 * @param paletteOffset First palette index the result may use; added to the stored index.
 * @param paletteSize Number of palette entries the result may use.
 * @return Not meaningful (callers ignore it).
 */
int __cdecl bitmap_ScaleBlitPalette_532640(struct insane_bitmap *dstBitmap,
                                           struct insane_bitmap *srcBitmap,
                                           int dstX, int dstY, int dstWidth, int dstHeight,
                                           int srcX, int srcY, int srcWidth, int srcHeight,
                                           const struct hal_color_rgba *palette,
                                           int paletteOffset, int paletteSize);

/**
 * @brief Add one source row, between two fractional x positions, to the running sums of the
 *        area-averaging scale used by ScaleBlitPalette.
 * @details Positions are 12-bit fixed point (4096 = one pixel); source bytes are palette indices. The
 *          first and last partial pixels are weighted by @p yWeight; whole pixels contribute colour <<
 *          12 with weight 4096 and ignore @p yWeight. @p accumAlpha is not used.
 */
void __cdecl bitmap_AccumulateArea_5328EC(int *accumR, int *accumG, int *accumB,
                                          int *accumWeight, int *accumAlpha,
                                          const unsigned char *srcRow,
                                          const struct hal_color_rgba *palette,
                                          int xStart, int xEnd, int yWeight);

/**
 * @brief Stretches a rectangle of a bitmap into a rectangle of another bitmap (nearest neighbour).
 * @param dstBitmap Destination bitmap.
 * @param clipRect Clip rectangle in the destination, or NULL for all of it.
 * @param dstX Left edge in the destination.
 * @param dstY Top edge in the destination.
 * @param dstWidth Width in the destination.
 * @param dstHeight Height in the destination.
 * @param srcBitmap Source bitmap; same bytes per pixel as dstBitmap.
 * @param srcX Left edge in the source.
 * @param srcY Top edge in the source.
 * @param srcWidth Width in the source.
 * @param srcHeight Height in the source.
 * @return Not meaningful (callers ignore it).
 * @details Draws dstHeight horizontal lines of dstWidth pixels from (dstX, dstY), each with
 *          bitmap_DrawLineTextured_5340D0 sampling one source row of srcWidth pixels. The source row
 *          advances by a Bresenham step of srcHeight per destination row. The destination is clipped to
 *          clipRect by the line routine; the source rectangle is not clipped. The source starts at
 *          (srcX, srcY).
 */
int __cdecl bitmap_ScaleBlit_532AE0(struct insane_bitmap *dstBitmap, struct rect_xywh *clipRect,
                                    int dstX, int dstY, int dstWidth, int dstHeight,
                                    struct insane_bitmap *srcBitmap,
                                    int srcX, int srcY, int srcWidth, int srcHeight);

/**
 * @brief Blits a source bitmap onto a destination at (x, y), clipped and flipped vertically, converting
 *        the pixel format row by row.
 * @param dstBitmap Destination bitmap.
 * @param clipRect Clip rectangle in the destination, or NULL for all of it.
 * @param x Destination column of the source's left edge.
 * @param y Destination row of the source's top edge.
 * @param srcBitmap Source bitmap.
 * @param startIndex First palette index, passed on to BlitRow.
 * @return Not meaningful (callers ignore it).
 */
int __cdecl bitmap_Blit_533267(struct insane_bitmap *dstBitmap,
                               struct rect_xywh *clipRect, int x, int y,
                               struct insane_bitmap *srcBitmap, int startIndex);

/**
 * @brief Blits an 8-bit source with a stencil: pixels whose palette entry has its alpha high bit set
 *        are drawn, the others are skipped.
 * @param dstBitmap Destination bitmap.
 * @param clipRect Clip rectangle in the destination, or NULL for all of it.
 * @param x Destination column of the source's left edge.
 * @param y Destination row of the source's top edge.
 * @param srcBitmap Source bitmap.
 * @param palette Palette used when srcBitmap has none.
 * @param alpha Blend strength; 0 draws nothing.
 * @param stencilColor Value written for stencil pixels in the 8-bit to 8-bit case.
 * @return Depth counter after the call, or alpha when it is 0.
 */
int __cdecl bitmap_BlitMasked_533420(struct insane_bitmap *dstBitmap,
                                     struct rect_xywh *clipRect, int x, int y,
                                     struct insane_bitmap *srcBitmap, void *palette,
                                     unsigned short alpha, unsigned int stencilColor);

/**
 * @brief Converts 8-bit palette indices to destination pixels through a lookup table.
 * @param dst Destination pixels.
 * @param srcIndices Source palette indices.
 * @param pixelCount Number of pixels.
 * @param dstBpp Destination bytes per pixel (low byte used).
 * @param convTable 256 entries of dstBpp bytes.
 *
 * Original: bitmap.c
 */
void __cdecl bitmap_BlitPalette8_533CA4(void *dst, const unsigned char *srcIndices,
                                        unsigned int pixelCount, int dstBpp,
                                        void *convTable);

/* ------------------------------------------------------------------ */
/*  Transform + format conversion (4.4d)                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Copies a bitmap rotated by 90 degrees clockwise, clipped.
 * @param dstBitmap Destination bitmap.
 * @param clipRect Clip rectangle in the destination, or NULL for all of it.
 * @param x Destination column of the rotated image's left edge.
 * @param y Destination row of the rotated image's top edge.
 * @param srcBitmap Source bitmap.
 * @return Not meaningful (callers ignore it).
 * @details The result is srcBitmap->height wide and srcBitmap->width high: source column j (read from
 *          the bottom row upwards) becomes destination row j. Clipped to clipRect (NULL = the whole
 *          destination); nothing is done when the bitmaps differ in bytes per pixel or the clipped area
 *          is empty. 1 to 4 bytes per pixel.
 */
int __cdecl bitmap_Rotate90_532B90(struct insane_bitmap *dstBitmap, struct rect_xywh *clipRect,
                                   int x, int y, struct insane_bitmap *srcBitmap);

/**
 * @brief Copies a bitmap mirrored left to right, clipped.
 * @param dstBitmap Destination bitmap.
 * @param clipRect Clip rectangle in the destination, or NULL for all of it.
 * @param x Destination column of the image's left edge.
 * @param y Destination row of the image's top edge.
 * @param srcBitmap Source bitmap.
 * @return Not meaningful (callers ignore it).
 * @details Each source row is read from its last pixel to its first. Clipped to clipRect (NULL = the
 *          whole destination); nothing is done when the bitmaps differ in bytes per pixel or the
 *          clipped area is empty. 1 to 4 bytes per pixel.
 */
int __cdecl bitmap_FlipHorizontal_532EFF(struct insane_bitmap *dstBitmap, struct rect_xywh *clipRect,
                                         int x, int y, struct insane_bitmap *srcBitmap);

/* ------------------------------------------------------------------ */
/*  ARGB32 conversion (4.4d)                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Converts ARGB32 entries (bytes R, G, B, A in memory) to the pixel format of dstBitmap.
 * @param dst Output pixels, dstBitmap->bytesPerPixel bytes each.
 * @param dstBitmap Destination bitmap format.
 * @param count Number of entries.
 * @param palette Not used.
 * @param srcARGB Source entries, 4 bytes each.
 * @return 0 on success, -1 for an unsupported destination format.
 * @details Destination colour model 1 (RGB) or 2 (RGBA); every channel is written as (mask & byte) <<
 *          shift >> loss. For 2-byte colour model 1 formats with shifts 10/5/0, 0/5/11 and 11/5/0 the
 *          fast converters bitmap_ARGB32toRGB555_533DFC, bitmap_ARGB32toBGR565_533FF8 and
 *          bitmap_ARGB32toRGB565_533EFA are used. Model 1 writes 1 to 4 bytes per pixel, model 2 writes
 *          2 to 4. Also used to convert a palette into a lookup table (bitmap_BuildConvTable_52F520).
 */
int __cdecl bitmap_ConvertFromARGB32_53000E(void *dst,
                                            struct insane_bitmap *dstBitmap,
                                            unsigned int count, void *palette,
                                            const void *srcARGB);

/**
 * @brief Converts pixels of any supported format to ARGB32 (bytes R, G, B, A in memory).
 * @param srcPixels Source pixels.
 * @param srcFormat Source bitmap format.
 * @param pixelCount Number of pixels.
 * @param palette Fallback palette for an indexed source, or NULL.
 * @param dstARGB Destination ARGB32 buffer.
 * @return 0 on success, -1 for an unsupported format or a missing palette.
 * @details By source colour model: 0 (indexed) expands through the palette slot of srcFormat or, when
 *          that is NULL, palette (bitmap_BlitPalette8_533CA4, 4 bytes per entry); 1 (RGB) extracts each
 *          channel as mask & (pixel >> shift << loss) with alpha 0xFF, for 2, 3 and 4 bytes per pixel;
 *          2 (RGBA) the same plus the alpha channel. 16-bit colour model 1 formats with shifts 10/5/0,
 *          0/5/11 and 11/5/0 go to bitmap_RGB555toARGB32_533E76, bitmap_BGR565toARGB32_534065 and
 *          bitmap_RGB565toARGB32_533F74.
 */
int __cdecl bitmap_ConvertToARGB32_52F874(const void *srcPixels,
                                          struct insane_bitmap *srcFormat,
                                          unsigned int pixelCount,
                                          void *palette, unsigned int *dstARGB);

/**
 * @brief Looks up 16-bit indices in a table and stores the entries as 1 to 4 byte pixels.
 * @param dst Output pixels.
 * @param srcIndices 16-bit table indices.
 * @param pixelCount Number of indices.
 * @param dstBytesPerPixel Bytes per output pixel (1..4).
 * @param convTable Lookup table with 16-bit indices, entries of dstBytesPerPixel bytes.
 * @details For each of pixelCount source indices, dst receives convTable[index] with an entry size of
 *          dstBytesPerPixel (1, 2, 3 or 4; any other value does nothing). Two indices per iteration for
 *          2 bytes; the 3-byte case stores a dword at each destination pixel, so the last pixel writes
 *          one byte past the row. The loops are do-while with a signed count: pixelCount 0 still
 *          converts one pixel (for 2 bytes, one extra pair). A hand-written routine with a stack frame
 *          (pusha / popa), so all registers are preserved.
 */
void __cdecl bitmap_RemapIndices16_533D46(void *dst, const unsigned short *srcIndices,
                                          unsigned int pixelCount, int dstBytesPerPixel,
                                          const void *convTable);

/**
 * @brief 256 rows of 256 bytes: @c AlphaLUT[alpha][value] =
 *        (alpha * value) >> 8 (computed at module-Init time).
 *
 * The shipped game binary embeds a baked-in table with the same layout;
 * the port computes it instead of bundling a 64 KiB binary resource.
 * Row 0 (alpha = 0) is all zeros so the "transparent source" case
 * reduces to pass-through destination, matching the original.
 *
 * Original: bitmap_AlphaLUT (bitmap.c @ 0x5C27F0).
 */
extern unsigned char bitmap_AlphaLUT_5C27F0[256][256];

/* ------------------------------------------------------------------ */

/**
 * @brief Apply a contrast and brightness adjustment to @p count palette entries.
 * @param dst Output entries.
 * @param count Number of entries.
 * @param contrast Stretch around 128, in 1/128 units.
 * @param brightness Value added to each channel.
 * @param src Input entries.
 * @details Each of red, green and blue becomes clamp(brightness + (contrast + 128) * in / 128 -
 *          contrast, 0, 255) and the alpha byte is copied. @p dst and @p src may be the same array.
 */
void __cdecl bitmap_ApplyColorIntensity_51D12D(struct hal_color_rgba *dst, int count,
                                               int contrast, int brightness,
                                               const struct hal_color_rgba *src);

#ifdef __cplusplus
}
#endif
