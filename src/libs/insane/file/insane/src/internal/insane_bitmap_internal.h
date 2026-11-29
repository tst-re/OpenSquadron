#pragma once

/**
 * @file insane_bitmap_internal.h
 * @brief Private INSANE Bitmap module state -- module globals cached
 *        at Init/Startup time, the 256-entry median-cut @c ColorBucket
 *        table, and the assorted scratch buffers consumed by the 4.4b
 *        (draw), 4.4c (blit/composite) and 4.4d (transform/convert) TUs.
 *
 * Struct-layout invariants are enforced at compile time; touching the
 * layout invalidates binary-compatible round-trip assumptions and must
 * be revalidated against the decompiler export.
 */

#include <stddef.h>

#include "insane/bitmap.h"
#include "insane/memory.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Struct-layout guards                                                */
/* ------------------------------------------------------------------ */

_Static_assert(sizeof(struct insane_bitmap) == 0x54,
               "insane_bitmap size changed -- binary layout regression.");
_Static_assert(offsetof(struct insane_bitmap, pixels)        == 0x00, "pixels offset");
_Static_assert(offsetof(struct insane_bitmap, width)         == 0x04, "width offset");
_Static_assert(offsetof(struct insane_bitmap, height)        == 0x08, "height offset");
_Static_assert(offsetof(struct insane_bitmap, bytesPerPixel) == 0x0C, "bytesPerPixel offset");
_Static_assert(offsetof(struct insane_bitmap, bitsPerPixel)  == 0x10, "bitsPerPixel offset");
_Static_assert(offsetof(struct insane_bitmap, stride)        == 0x14, "stride offset");
_Static_assert(offsetof(struct insane_bitmap, field_18)      == 0x18, "field_18 offset");
_Static_assert(offsetof(struct insane_bitmap, field_1C)      == 0x1C, "field_1C offset");
_Static_assert(offsetof(struct insane_bitmap, colorModel)    == 0x20, "colorModel offset");
_Static_assert(offsetof(struct insane_bitmap, rSlot)         == 0x24, "rSlot offset");
_Static_assert(offsetof(struct insane_bitmap, gSlot)         == 0x28, "gSlot offset");
_Static_assert(offsetof(struct insane_bitmap, bBits)         == 0x2C, "bBits offset");
_Static_assert(sizeof(union insane_bitmap_rSlot) == 4 && sizeof(union insane_bitmap_gSlot) == 4,
               "bitmap slot unions must be one int wide");
_Static_assert(offsetof(struct insane_bitmap, aLoss)         == 0x50, "aLoss offset");

_Static_assert(sizeof(struct insane_bitmap_vtable) == 0x0C,
               "insane_bitmap_vtable size changed -- binary layout regression.");
_Static_assert(sizeof(struct video_getbm_vtable) == 0x08,
               "video_getbm_vtable minimum size -- VIDEO port may extend.");

/* ------------------------------------------------------------------ */
/*  Module constants                                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Number of median-cut color buckets. Original: 256 (matches the
 *        8-bit palette quantiser's maximum output count). The
 *        @c bitmap_ColorBuckets_6B4988 array is statically sized to
 *        this value in BITMAP.C.
 */
#define BITMAP_COLOR_BUCKET_COUNT 256

/**
 * @brief Number of ints in the SubdivideColorSpace scratch histogram.
 *
 * BuildColorRangeLUT zero-initialises a local @c v6[1024] buffer before
 * invoking SubdivideColorSpace; the value is preserved here so the
 * constant is visible to callers (and tests) that need to replicate
 * the setup.
 */
#define BITMAP_SUBDIVIDE_SCRATCH_INT_COUNT 1024

/* ------------------------------------------------------------------ */
/*  ColorBucket -- median-cut scratch record, 64 bytes.                */
/* ------------------------------------------------------------------ */

/**
 * @brief Palette / pixel entry used by the quantiser: red, green, blue and
 *        an alpha (or unused) byte.
 *
 * Original: hal_color_rgba. The public header only forward-declares the
 * struct; the definition is private to the insane library.
 */
struct hal_color_rgba {
    unsigned char r;
    unsigned char g;
    unsigned char b;
    unsigned char a;
};
_Static_assert(sizeof(struct hal_color_rgba) == 4, "hal_color_rgba must be 4 bytes");

/**
 * @brief One box of the median-cut quantiser.
 *
 * 64 bytes per entry; 256 entries in @c bitmap_ColorBuckets_6B4988 giving a
 * 16 KiB static footprint. The 64-byte stride is binary-significant: the
 * bubble sort in SubdivideColorSpace swaps whole boxes with a 64-byte copy.
 *
 * @c min / @c max / @c rep are 3-int arrays (red, green, blue): inclusive
 * lower bound, exclusive upper bound (initially 256) and the representative
 * colour (weighted mean, rounded up).
 *
 * @c weightSum is the total weight of the colours inside the box. It is also
 * what SubdivideColorSpace reports through its optional @c outWeightSums
 * array.
 *
 * @c sqError holds, per channel, sum(w * c * c) - weightSum * rep * rep; the
 * split loop in SplitLargestBucket splits the box and channel with the
 * largest value. An empty box gets -1.0 in every channel.
 */
struct bitmap_ColorBucket {
    int    min[3];          /**< +0x00..+0x0B inclusive lower R/G/B. */
    int    max[3];          /**< +0x0C..+0x17 exclusive upper R/G/B; init = 256. */
    int    rep[3];          /**< +0x18..+0x23 representative R/G/B of the box. */
    int    weightSum;       /**< +0x24 total weight of the colours in the box. */
    double sqError[3];      /**< +0x28..+0x3F squared error per R/G/B channel. */
};

_Static_assert(sizeof(struct bitmap_ColorBucket) == 0x40,
               "bitmap_ColorBucket must be 64 bytes (median-cut stride invariant).");
_Static_assert(offsetof(struct bitmap_ColorBucket, min)       == 0x00,  "min offset");
_Static_assert(offsetof(struct bitmap_ColorBucket, max)       == 0x0C,  "max offset");
_Static_assert(offsetof(struct bitmap_ColorBucket, rep)       == 0x18,  "rep offset");
_Static_assert(offsetof(struct bitmap_ColorBucket, weightSum) == 0x24,  "weightSum offset");
_Static_assert(offsetof(struct bitmap_ColorBucket, sqError)   == 0x28,  "sqError offset");

/**
 * @brief Allocation block of a bitmap: two reserved ints, the
 *        @ref insane_bitmap descriptor, then the pixels (and, for an indexed
 *        bitmap with a palette, room for the palette entries).
 *
 * The handle handed to callers points at @c bitmap; the pixel pointer is
 * @c block + 1 and bitmap_Free_50DAE8 frees @c handle - 8.
 *
 * Original: bitmap_Block (92 bytes).
 */
struct bitmap_Block {
    int                  reserved[2];
    struct insane_bitmap bitmap;
};
_Static_assert(sizeof(struct bitmap_Block) == 92, "bitmap_Block must be 92 bytes");
_Static_assert(offsetof(struct bitmap_Block, bitmap) == 8, "bitmap_Block.bitmap offset");

/* ------------------------------------------------------------------ */
/*  Cross-TU module state.                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Cached @c MEMORY.workspace vtable resolved by
 *        @ref bitmap_Startup_50D237.
 *
 * Original: bitmap_MemoryService (bitmap.c @ 0x6B4810).
 */
extern struct memory_buffers_vtable *bitmap_MemoryService_6B4810;

/**
 * @brief Cached LecShare singleton captured by
 *        @ref bitmap_InitBitmapModule_50D1D0.
 *
 * Original: bitmap_Share (bitmap.c @ 0x6B4814).
 */
extern struct lec_share *bitmap_Share_6B4814;

/**
 * @brief Cached opaque module parameter, forwarded as-is to each
 *        @c GetService call.
 *
 * Original: bitmap_Config (bitmap.c @ 0x6B4818).
 */
extern void *bitmap_Config_6B4818;

/**
 * @brief Cached @c VIDEO.getbm vtable; NULL when VIDEO is absent.
 *
 * Original: bitmap_VideoService (bitmap.c @ 0x6B481C).
 */
extern struct video_getbm_vtable *bitmap_VideoService_6B481C;

/**
 * @brief Median-cut bucket table (256 * 64 bytes = 16 KiB).
 *
 * Written by @ref bitmap_SubdivideColorSpace_51C61D (and its sub-helpers
 * @c bitmap_sub_51CB26 / @c bitmap_sub_51CD7E) and read by
 * @ref bitmap_BuildColorRangeLUT_51C842.
 *
 * Original: bitmap_ColorBuckets (bitmap.c @ 0x6B4988).
 */
extern struct bitmap_ColorBucket bitmap_ColorBuckets_6B4988[BITMAP_COLOR_BUCKET_COUNT];

/**
 * @brief Current bucket count, bumped inside SubdivideColorSpace's
 *        split loop. Retained across calls in the original binary --
 *        not reset at function entry.
 *
 * Original: bitmap_NumBuckets (bitmap.c @ 0x6B8988).
 */
extern int bitmap_NumBuckets_6B8988;

/* ------------------------------------------------------------------ */
/*  Shared scratch buffers (populated progressively by 4.4b/c/d).      */
/* ------------------------------------------------------------------ */

/**
 * @brief 2560-entry scratch row used by ARGB32 conversion paths
 *        (@c ConvertToARGB32 and the blit compositors).
 *
 * Only declared here so the 4.4a TU can reserve the storage once;
 * 4.4c is the first sub-milestone that actually reads/writes it.
 *
 * Original: bitmap_SrcARGB (bitmap.c @ 0x6B9E88).
 */
extern unsigned int bitmap_SrcARGB_6B9E88[2560];

/**
 * @brief Paired destination-side scratch row (see
 *        @ref bitmap_SrcARGB_6B9E88).
 *
 * Original: bitmap_DstARGB (bitmap.c @ 0x6BC688).
 */
extern unsigned int bitmap_DstARGB_6BC688[2560];

/**
 * @brief Current screen depth cache, written by @c Create(format=-1).
 *
 * Original: bitmap_depth (bitmap.c @ 0x6BEE88).
 */
extern int bitmap_depth_6BEE88;

/**
 * @brief Ring-buffer index used by the temp-blit path.
 *
 * Original: bitmap_TempBufferIndex (bitmap.c @ 0x6BEE8C).
 */
extern int bitmap_TempBufferIndex_6BEE8C;

/**
 * @brief Ping/pong temp rows paired with @ref bitmap_TempBufferIndex_6BEE8C.
 *
 * Original: bitmap_TempARGB (bitmap.c @ 0x6BEE98).
 */
extern unsigned int bitmap_TempARGB_6BEE98[2560];

/**
 * @brief Second ping/pong temp row.
 *
 * Original: bitmap_TempBuffer (bitmap.c @ 0x728D00).
 */
extern unsigned int bitmap_TempBuffer_728D00[2560];

/**
 * @brief Precomputed channel-mask table @c {0, 128, 192, 224, ..., 0}.
 *
 * Values are the high-order bit masks for 1..8-bit channels, baked at
 * compile time from the decompiler export.
 *
 * Original: bitmap_ChannelMaskTable (bitmap.c @ 0x635CB0).
 */
extern int bitmap_ChannelMaskTable_635CB0[10];

/* ------------------------------------------------------------------ */
/*  Internal helpers (median-cut sub-functions).                        */
/* ------------------------------------------------------------------ */

/** @brief Recompute the statistics of one box (total weight, representative colour, squared error per
 *  channel). */
void __cdecl bitmap_UpdateBucketStats_51CB26(struct bitmap_ColorBucket *bucket,
                                             const struct hal_color_rgba *pixels,
                                             int pixelCount, int *weights);

/** @brief Split the box with the largest squared error along the channel of that error. */
void __cdecl bitmap_SplitLargestBucket_51CD7E(struct bitmap_ColorBucket *buckets,
                                              int bucketCount,
                                              const struct hal_color_rgba *pixels,
                                              int pixelCount, int *weights);

/* ------------------------------------------------------------------ */
/*  BlitMasked scanline workers + line-pattern rasterizer (4.4c).      */
/* ------------------------------------------------------------------ */

/** @brief Blends a solid stencil colour onto a destination through the alpha of the source. */
int __cdecl bitmap_BlitMasked16to16_53370D(unsigned short *dstPixels,
                                           struct insane_bitmap *dstFormat,
                                           unsigned short *srcPixels,
                                           struct insane_bitmap *srcFormat, void *palette,
                                           unsigned int width, int height, int alpha,
                                           unsigned int stencilColor, int depth);

/** @brief Stencil blend for an 8-bit indexed source (forwarder). */
int __cdecl bitmap_BlitMasked8to16_533A05(unsigned short *dstPixels,
                                          struct insane_bitmap *dstFormat,
                                          unsigned short *srcPixels,
                                          struct insane_bitmap *srcFormat, void *palette,
                                          unsigned int width, int height, int alpha,
                                          unsigned int stencilColor, int depth);

/** @brief Writes a stencil colour to an 8-bit destination wherever an 8-bit source pixel is opaque. */
int __cdecl bitmap_BlitMasked8to8_533A3A(unsigned char *dstPixels, struct insane_bitmap *dstBitmap,
                                         const unsigned char *srcPixels,
                                         struct insane_bitmap *srcBitmap,
                                         const struct hal_color_rgba *palette, int width,
                                         int height, int alpha, char stencilColor);

/** @brief Draws a clipped line whose pixels are taken from a source array (used for horizontal
 *  stretching). */
int __cdecl bitmap_DrawLineTextured_5340D0(struct insane_bitmap *dstBitmap, struct rect_xywh *clipRect,
                                          int x1, int y1, int x2, int y2, int srcLength,
                                          unsigned char *srcPixels);

/* ------------------------------------------------------------------ */
/*  BlitMasked re-entrancy state (4.4c).                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Recursion counter for BlitMasked. Guards the dispatch to
 *        scanline workers against self-reentry from the alpha-blend
 *        ARGB32 round-trip. Matches the @c bitmap_depth_6BEE88 pattern
 *        used by @ref bitmap_Composite_52EE70.
 *
 * Original: dword_6C5298 (bitmap.c @ 0x6C5298).
 */
extern int bitmap_MaskedDepth_6C5298;

/**
 * @brief 10240-byte scratch region used by @ref bitmap_BlitMasked16to16_53370D as
 *        the destination-side ARGB32 conversion staging area. The
 *        @c 8 * a11 stride used by the helper gives two nested
 *        invocation slots (depth 0 and depth 1).
 *
 * Original: unk_6C2A98 (bitmap.c @ 0x6C2A98). Sized to match
 * @ref bitmap_TempARGB_6BEE98 so a single-row (1280 px) ARGB32 buffer
 * fits comfortably at both recursion depths.
 */
extern unsigned int bitmap_MaskedScratch_6C2A98[2560];

/* ------------------------------------------------------------------ */
/*  Fast-path format conversion helpers (4.4d).                         */
/*                                                                     */
/*  @ref bitmap_ConvertFromARGB32_53000E and                           */
/*  @ref bitmap_ConvertToARGB32_52F874 dispatch to these six         */
/*  specialised converters when the source / destination bitmap        */
/*  matches one of the three 16bpp RGB/BGR layouts supported by the    */
/*  original game (RGB555, RGB565, BGR565). Every converter processes  */
/*  two pixels per loop iteration; the odd-count prelude handles       */
/*  @c pixelCount & 1.                                                 */
/* ------------------------------------------------------------------ */

/** @brief Converts ARGB32 entries (bytes R, G, B, A in memory) to RGB555 words (0RRRRRGGGGGBBBBB). */
void __cdecl bitmap_ARGB32toRGB555_533DFC(unsigned short *dst,
                                          const unsigned int *srcARGB, unsigned int count);

/** @brief Convert RGB555 entries to ARGB32.
 *  Quirk: the two scratch parameters of the decompiler output are never inputs; the port keeps them as locals. */
void __cdecl bitmap_RGB555toARGB32_533E76(unsigned int *dstARGB,
                                          const unsigned short *srcRGB555,
                                          unsigned int pixelCount);

/** @brief Convert ARGB32 entries to RGB565 (not BGR565, as older notes had it). */
void __cdecl bitmap_ARGB32toRGB565_533EFA(unsigned short *dst,
                                          const unsigned int *srcARGB,
                                          unsigned int pixelCount);

/** @brief Converts RGB565 pixels to ARGB32. */
void __cdecl bitmap_RGB565toARGB32_533F74(unsigned int *dstARGB,
                                          const unsigned short *srcRGB565,
                                          unsigned int pixelCount);

/** @brief Convert ARGB32 entries to BGR565. */
void __cdecl bitmap_ARGB32toBGR565_533FF8(unsigned short *dst, const unsigned int *srcARGB,
                                          unsigned int count);

void __cdecl bitmap_BGR565toARGB32_534065(unsigned int *dstARGB,
                                          const unsigned short *srcBGR565,
                                          unsigned int pixelCount);

/**
 * @brief Row copy with x87 bulk blocks (port-only copy of
 *        rogueMemory_Copy_4EA239); see insane_bitmap_blit.c.
 */
void __cdecl bitmap_CopyRowBytes(void *dst, const void *src, int size);

/**
 * @brief Populate @ref bitmap_AlphaLUT_5C27F0 with the alpha * value
 *        table. Called once from @ref bitmap_InitBitmapModule_50D1D0.
 */
void bitmap_InitAlphaLUT_44d(void);

#ifdef __cplusplus
}
#endif
