/**
 * @file insane.c
 * @brief scoundrel_api insane group: drawing, fill, xor, blit and LUT primitives of the insane bitmap module as flat
 *        __cdecl exports, plus scoundrel_insane_PointInRect.
 *
 * Ported 1:1 from the obsolete insane_wrapper.c (entry points renamed, Ping dropped). Bitmaps and clip rectangles are
 * caller-owned memory passed as pointers to the engine's struct insane_bitmap / struct rect_xywh (the layouts are
 * mirrored by the managed side); the group never allocates. Indexed (colorModel 0) paths need no initialisation; the RGB /
 * RGBA alpha-blend paths need scoundrel_insane_InitAlphaLUT once. Declarations: scoundrel_api_insane.h.
 */

#include "scoundrel_api.h"
#include "insane/insane.h"
#include "insane/bitmap.h"

/* bitmap_InitAlphaLUT_44d lives in the module's internal header; the
 * wrapper's include path picks up libs/insane/src so we can expose
 * it to C# callers that want to play with alpha blending on RGB/RGBA
 * buffers without running the full insane_InitBitmapModule sequence. */
#include "internal/insane_bitmap_internal.h"

/* ------------------------------------------------------------------ */
/*  One-shot init for alpha blending paths                              */
/* ------------------------------------------------------------------ */

SCOUNDREL_API_EXPORT void scoundrel_insane_InitAlphaLUT(void) {
    bitmap_InitAlphaLUT_44d();
}

/* ------------------------------------------------------------------ */
/*  Drawing primitives (4.4b)                                           */
/* ------------------------------------------------------------------ */

SCOUNDREL_API_EXPORT void scoundrel_insane_DrawHLine(
    struct insane_bitmap *bm, struct rect_xywh *clip,
    int x, int y, int width, int color)
{
    bitmap_DrawHLine_531BEE(bm, clip, x, y, width, color);
}

SCOUNDREL_API_EXPORT void scoundrel_insane_DrawVLine(
    struct insane_bitmap *bm, struct rect_xywh *clip,
    int x, int y, int height, int color)
{
    bitmap_DrawVLine_531D2C(bm, clip, x, y, height, color);
}

SCOUNDREL_API_EXPORT void scoundrel_insane_DrawLine(
    struct insane_bitmap *bm, struct rect_xywh *clip,
    int x1, int y1, int x2, int y2, int color)
{
    bitmap_DrawLine_5309E0(bm, clip, x1, y1, x2, y2, color);
}

SCOUNDREL_API_EXPORT void scoundrel_insane_DrawRect(
    struct insane_bitmap *bm, struct rect_xywh *clip,
    int x, int y, int width, int height, int color)
{
    bitmap_DrawRect_531F90(bm, clip, x, y, width, height, color);
}

SCOUNDREL_API_EXPORT void scoundrel_insane_DrawCircle(
    struct insane_bitmap *bm, struct rect_xywh *clip,
    int x1, int y1, int x2, int y2, int color)
{
    bitmap_DrawCircle_5323B0(bm, clip, x1, y1, x2, y2, color);
}

SCOUNDREL_API_EXPORT void scoundrel_insane_DrawRect3D(
    struct insane_bitmap *bm, struct rect_xywh *clip,
    int x, int y, int width, int height,
    short highlight, short fill, short shadow)
{
    bitmap_DrawRect3D_5B8D30(bm, clip, x, y, width, height,
                             highlight, fill, shadow);
}

/* ------------------------------------------------------------------ */
/*  Fill primitives (4.4b)                                              */
/* ------------------------------------------------------------------ */

SCOUNDREL_API_EXPORT void scoundrel_insane_Fill(
    struct insane_bitmap *bm, unsigned int color)
{
    bitmap_Fill_52EDE0(bm, color);
}

SCOUNDREL_API_EXPORT void scoundrel_insane_FillRect(
    struct insane_bitmap *bm, struct rect_xywh *clip,
    int x, int y, int width, int height, short color)
{
    bitmap_FillRect_530830(bm, clip, x, y, width, height, color);
}

SCOUNDREL_API_EXPORT void scoundrel_insane_AlphaFillRect(
    struct insane_bitmap *bm, struct rect_xywh *clip,
    int x, int y, int width, int height, int color, int alpha)
{
    bitmap_AlphaFillRect_532030(bm, clip, x, y, width, height, color, alpha);
}

/* ------------------------------------------------------------------ */
/*  Xor primitives (4.4b)                                               */
/* ------------------------------------------------------------------ */

SCOUNDREL_API_EXPORT void scoundrel_insane_XorRect(
    struct insane_bitmap *bm, struct rect_xywh *clip,
    int x, int y, int width, int height, char xorValue)
{
    bitmap_XorRect_5B8DF0(bm, clip, x, y, width, height, xorValue);
}

SCOUNDREL_API_EXPORT void scoundrel_insane_XorRectOutline(
    struct insane_bitmap *bm, struct rect_xywh *clip,
    int x, int y, int width, int height, char xorValue)
{
    bitmap_XorRectOutline_5B8F90(bm, clip, x, y, width, height, xorValue);
}

/* ------------------------------------------------------------------ */
/*  Pattern primitives (4.4b)                                           */
/* ------------------------------------------------------------------ */

SCOUNDREL_API_EXPORT void scoundrel_insane_DrawPatternLine(
    struct insane_bitmap *bm, struct rect_xywh *clip,
    int x1, int y1, int x2, int y2,
    int patternLen, unsigned char *pattern, char transparentColor)
{
    bitmap_DrawPatternLine_5B9190(bm, clip, x1, y1, x2, y2,
                                  patternLen, pattern, transparentColor);
}

SCOUNDREL_API_EXPORT void scoundrel_insane_DrawPatternLineSolid(
    struct insane_bitmap *bm, struct rect_xywh *clip,
    int x1, int y1, int x2, int y2,
    int patternLen, unsigned char *pattern)
{
    bitmap_DrawPatternLineSolid_5BA440(bm, clip, x1, y1, x2, y2,
                                       patternLen, pattern);
}

SCOUNDREL_API_EXPORT void scoundrel_insane_FillPatternRect(
    struct insane_bitmap *bm, struct rect_xywh *clip,
    int x, int y, int width, int height,
    unsigned char *pattern, int patternW, int patternH)
{
    bitmap_FillPatternRect_5B90F6(bm, clip, x, y, width, height,
                                  pattern, patternW, patternH);
}

/* ------------------------------------------------------------------ */
/*  Blit family (4.4c) -- same-format fastpath + masked stencil         */
/* ------------------------------------------------------------------ */

/**
 * Rectangle memcpy between two bitmaps, 8bpp indexed.
 *
 * Wraps @ref bitmap_CopyRect_5307C0 which takes pre-computed pixel
 * base pointers (cast to @c int) and explicit strides. We pre-compute
 * the pointer offsets here and pass all zeros for @c srcY / @c srcX /
 * @c dstX / @c dstY so the native function sees a straight row-by-row
 * memcpy (this matches how BlitDefault calls it).
 */
SCOUNDREL_API_EXPORT void scoundrel_insane_CopyRect(
    struct insane_bitmap *srcBm, struct insane_bitmap *dstBm,
    int srcX, int srcY, int dstX, int dstY,
    int width, int height)
{
    char *srcBase = (char *)srcBm->pixels + srcY * srcBm->stride
                    + srcX * srcBm->bytesPerPixel;
    char *dstBase = (char *)dstBm->pixels + dstY * dstBm->stride
                    + dstX * dstBm->bytesPerPixel;
    bitmap_CopyRect_5307C0(dstBase, srcBase,
                           0, 0, 0, 0,
                           (unsigned int)(width * srcBm->bytesPerPixel),
                           height, dstBm->stride, srcBm->stride);
}

/**
 * Bottom-up row-copy blit. For same-format src and dst the src rows
 * are read from bottom to top, so dst[0] receives src[height-1]; the
 * result is visually mirrored vertically. Exercises the
 * @ref bitmap_BlitRow_52F592 same-format fastpath internally.
 */
SCOUNDREL_API_EXPORT void scoundrel_insane_Blit(
    struct insane_bitmap *dstBm, struct rect_xywh *clip,
    int dstX, int dstY, struct insane_bitmap *srcBm)
{
    bitmap_Blit_533267(dstBm, clip, dstX, dstY, srcBm, 0);
}

/**
 * Top-down clipped blit. For same-format src and dst this reduces to
 * @ref bitmap_CopyRect_5307C0 (memcpy per row); the slow path runs
 * @ref bitmap_BlitRow_52F592 which builds a conversion table when the
 * destination is 8bpp indexed and the source is a different format.
 */
SCOUNDREL_API_EXPORT void scoundrel_insane_BlitDefault(
    struct insane_bitmap *srcBm, struct rect_xywh *srcRect,
    int srcX, int srcY, struct insane_bitmap *dstBm)
{
    bitmap_BlitDefault_52EAA7(srcBm, srcRect, srcX, srcY, dstBm, NULL, NULL);
}

/**
 * Palette-alpha stencil blit, 8bpp indexed only. Where the source
 * pixel's palette entry has its alpha byte bit 0x80 set, the
 * destination pixel is overwritten with the constant @p stencilColor
 * (the @c a9 parameter; NOT the source pixel). Classic use: drawing a
 * silhouette of a sprite in a single flat colour.
 *
 * @p palette is a pointer to a 4-bytes-per-entry RGBA palette whose
 * alpha byte drives the mask. @p alpha is the "recursion depth" param
 * the original uses for its guard (pass 0xFF for a normal call).
 */
SCOUNDREL_API_EXPORT void scoundrel_insane_BlitMasked(
    struct insane_bitmap *dstBm, struct rect_xywh *clip,
    int dstX, int dstY, struct insane_bitmap *srcBm,
    void *palette, unsigned short alpha, unsigned int stencilColor)
{
    bitmap_BlitMasked_533420(dstBm, clip, dstX, dstY, srcBm,
                             palette, alpha, stencilColor);
}

/**
 * Populate a caller-owned 8-bytes-per-entry colour range LUT from an
 * ARGB palette. Output slot layout per entry:
 * <c>{minR, minG, minB, paletteIndex, maxR, maxG, maxB, count}</c>.
 *
 * @p count must be 256 (the native function always runs
 * SubdivideColorSpace to exactly 256 buckets). Pass a @p lut array of
 * at least 8 * count bytes.
 */
SCOUNDREL_API_EXPORT void scoundrel_insane_BuildColorRangeLUT(
    unsigned char *lut, const unsigned int *palette, int offset, int count)
{
    bitmap_BuildColorRangeLUT_51C842((struct bitmap_ColorRange *)lut,
                                     (const struct hal_color_rgba *)palette, offset, count);
}

/**
 * Install a colour-range LUT as the module-global fast path used by
 * @ref bitmap_FindNearestColor_50163C. Must be set before calling
 * @ref scoundrel_insane_ScaleBlitPalette; otherwise FindNearestColor
 * falls through to the @ref bitmap_FindNearestColorBrute_51C400
 * recursion trap.
 *
 * Pass NULL to clear the global (safe after the scene finishes).
 */
SCOUNDREL_API_EXPORT void scoundrel_insane_SetColorRangeLUT(unsigned char *lut)
{
    bitmap_ColorRangeLUT_6A5F60 = (struct bitmap_ColorRange *)lut;
}

/**
 * Area-sampled scale blit with palette requantisation. Fixed-point
 * 12-bit area accumulator + FindNearestColor per output pixel.
 *
 * The first bitmap and rectangle are the destination (the output pixels are
 * written there), the second ones are the source that is sampled.
 *
 * Requires @ref scoundrel_insane_SetColorRangeLUT to have installed a
 * populated LUT first.
 */
SCOUNDREL_API_EXPORT void scoundrel_insane_ScaleBlitPalette(
    struct insane_bitmap *dstBitmap, struct insane_bitmap *srcBitmap,
    int dstX, int dstY, int dstWidth, int dstHeight,
    int srcX, int srcY, int srcWidth, int srcHeight,
    const unsigned int *palette, int paletteOffset, int paletteSize)
{
    bitmap_ScaleBlitPalette_532640(dstBitmap, srcBitmap,
                                   dstX, dstY, dstWidth, dstHeight,
                                   srcX, srcY, srcWidth, srcHeight,
                                   (const struct hal_color_rgba *)palette,
                                   paletteOffset, paletteSize);
}

/* ------------------------------------------------------------------ */
/*  Transform primitives (4.4d)                                         */
/*                                                                      */
/*  Rotate90 / FlipHorizontal operate on raw dword views of the          */
/*  bitmap struct; @ref insane_bitmap shares its first 6 dwords with     */
/*  the layout they expect (pixels / width / height / bytesPerPixel /    */
/*  bitsPerPixel / stride). @ref rect_xywh likewise mirrors the clip   */
/*  descriptor layout they want (x / y / width / height).               */
/* ------------------------------------------------------------------ */

SCOUNDREL_API_EXPORT void scoundrel_insane_Rotate90(
    struct insane_bitmap *dst, struct rect_xywh *clip,
    int dstX, int dstY, struct insane_bitmap *src)
{
    bitmap_Rotate90_532B90(dst, clip, dstX, dstY, src);
}

SCOUNDREL_API_EXPORT void scoundrel_insane_FlipHorizontal(
    struct insane_bitmap *dst, struct rect_xywh *clip,
    int dstX, int dstY, struct insane_bitmap *src)
{
    bitmap_FlipHorizontal_532EFF(dst, clip, dstX, dstY, src);
}

/** @brief Returns 1 when (px, py) lies inside rect [rx, rx+rw) x [ry, ry+rh). */
SCOUNDREL_API_EXPORT int scoundrel_insane_PointInRect(int rx, int ry, int rw, int rh,
                                                     int px, int py)
{
    struct rect_xywh rect;
    rect.x = rx;
    rect.y = ry;
    rect.width = rw;
    rect.height = rh;
    return rect_PointInRect_5508FB(&rect, px, py);
}
