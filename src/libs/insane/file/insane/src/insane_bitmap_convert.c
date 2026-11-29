/**
 * @file insane_bitmap_convert.c
 * @brief INSANE Bitmap module -- geometry transforms + pixel-format
 *        conversion primitives (milestone 4.4d).
 *
 * Ports the final 10 functions from BITMAP.C, closing out milestone 4:
 *
 *   Transform (2):
 *     - Rotate90           (90 deg clockwise, clip-aware, 1/2/3/4 bpp)
 *     - FlipHorizontal     (mirror Y, clip-aware, 1/2/3/4 bpp)
 *
 *   ARGB32 converters (2, main entry points):
 *     - ConvertToARGB32_52F874    (src -> ARGB32; fast paths for
 *                                   RGB555 / RGB565 / BGR565)
 *     - ConvertFromARGB32_53000E  (ARGB32 -> dst; fast paths for
 *                                   RGB555 / BGR565 / RGB565)
 *
 *   16bpp index-remap helper (1):
 *     - RemapIndices16_533D46     (hand-written routine; the decompiler once
 *                                   mistook it for a second copy of
 *                                   ConvertToARGB32)
 *
 *   Fast-path converters (6):
 *     - ARGB32toRGB555 (0x533DFC)
 *     - RGB555toARGB32 (0x533E76)
 *     - ARGB32toRGB565 (0x533EFA)
 *     - RGB565toARGB32 (0x533F74)
 *     - ARGB32toBGR565 (0x533FF8)
 *     - BGR565toARGB32 (0x534065)
 *
 * Also defines @ref bitmap_AlphaLUT_5C27F0 and its init helper
 * @c bitmap_InitAlphaLUT_44d, called once from
 * @ref bitmap_InitBitmapModule_50D1D0. The shipped binary bakes a
 * 64 KiB precomputed table into @c .data; the port generates the
 * same layout at Init time via @c LUT[a][v] = (a * v) >> 8.
 *
 * @c __usercall entry points -- including the register-temporary
 * @c tmp1 / @c tmp2 / @c tmp parameters on the format converters --
 * are promoted to @c __cdecl. The register-temp slots vanish in the
 * port (they were never semantic inputs in the original; the decompiler surfaced
 * them as parameters because the ASM used EDX / EBX scratch without
 * a visible initialiser). This does not change observable behaviour:
 * the original function bodies immediately overwrite the register
 * before the first read.
 */

#include <stddef.h>
#include <string.h>

#include "insane/bitmap.h"

#include "internal/insane_bitmap_internal.h"

/* ------------------------------------------------------------------ */
/*  Byte / word aliasing helpers (mirrors the _draw.c / _blit.c TU).   */
/* ------------------------------------------------------------------ */

#define BM_LOBYTE(v)  (*((unsigned char  *)&(v) + 0))
#define BM_BYTE1(v)   (*((unsigned char  *)&(v) + 1))
#define BM_BYTE2(v)   (*((unsigned char  *)&(v) + 2))
#define BM_BYTE3(v)   (*((unsigned char  *)&(v) + 3))
#define BM_LOWORD(v)  (*((unsigned short *)&(v) + 0))
#define BM_HIWORD(v)  (*((unsigned short *)&(v) + 1))

#define BM_HIBYTE_R(v) ((unsigned char)(((v) >> 8) & 0xFFu))

/* Intrinsic rotate-left / rotate-right on 32-bit values. MSVC always
 * has _rotl / _rotr via <stdlib.h> -- use them where the decompiler emits the
 * __ROL4__ / __ROR4__ pseudo-ops. */
#include <stdlib.h>
#define BM_ROL32(x, n) ((unsigned int)_rotl((unsigned int)(x), (int)(n)))
#define BM_ROR32(x, n) ((unsigned int)_rotr((unsigned int)(x), (int)(n)))

/* ------------------------------------------------------------------ */
/*  AlphaLUT (64 KiB) + init helper.                                   */
/* ------------------------------------------------------------------ */

unsigned char bitmap_AlphaLUT_5C27F0[256][256];

/**
 * @brief Populate @ref bitmap_AlphaLUT_5C27F0 with the baked-in table.
 *
 * Formula: @c LUT[a][v] = (a * v) >> 8. Row 0 is all zeros (matches
 * the shipped binary's @c .data dump); row 255 maxes out at 254 rather
 * than 255 due to the pure bit-shift divisor -- a tiny approximation
 * of the mathematically-exact @c (a * v) / 255 we inherit from the
 * original.
 */
void bitmap_InitAlphaLUT_44d(void) {
    int a;
    int v;
    for (a = 0; a < 256; ++a) {
        for (v = 0; v < 256; ++v) {
            bitmap_AlphaLUT_5C27F0[a][v] = (unsigned char)((a * v) >> 8);
        }
    }
}

/* ------------------------------------------------------------------ */
/*  Rotate90 (0x532B90)                                                 */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_Rotate90_532B90(struct insane_bitmap *dstBitmap, struct rect_xywh *clipRect,
                                    int x, int y, struct insane_bitmap *srcBitmap) {
    unsigned int  *result;
    unsigned int  *v6;
    unsigned int  *v8;
    unsigned int  *v11;
    int            bytesPerPixel;
    int            dstRowSkip;
    unsigned char *dstCursor;
    unsigned char *srcCursor;
    unsigned int  *rowsLeft1;
    unsigned int  *rowsLeft2;
    unsigned int  *rowsLeft3;
    unsigned int  *rowsLeft4;
    int            colsLeft1;
    int            colsLeft2;
    int            colsLeft3;
    int            colsLeft4;
    unsigned char *colStart1;
    unsigned char *colStart2;
    unsigned char *colStart3;
    unsigned char *colStart4;
    int            srcStride;
    int            srcRowTrim;
    int            srcColSkip;
    unsigned int  *outRows;
    int            outCols;
    unsigned int   defaultRect[4];
    int            delta;

    if (!clipRect) {
        clipRect = (struct rect_xywh *)defaultRect;
        defaultRect[0] = 0;
        defaultRect[1] = 0;
        defaultRect[2] = dstBitmap->width;
        defaultRect[3] = dstBitmap->height;
    }
    srcColSkip = 0;
    srcRowTrim = 0;
    outCols = (int)srcBitmap->height;
    outRows = (unsigned int *)(ptrdiff_t)srcBitmap->width;
    delta = clipRect->x - x;
    if (delta > 0) {
        x   += delta;
        outCols  -= delta;
    }
    delta = (int)clipRect->y - y;
    if (delta > 0) {
        y   += delta;
        outRows   = (unsigned int *)((char *)outRows - delta);
        srcColSkip   = delta;
    }
    delta = outCols + x - clipRect->x - (int)clipRect->width;
    if (delta > 0) {
        outCols -= delta;
        srcRowTrim  = delta;
    }
    result = (unsigned int *)clipRect;
    delta = (int)(ptrdiff_t)outRows + y - (int)clipRect->y - (int)clipRect->height;
    if (delta > 0) {
        outRows = (unsigned int *)((char *)outRows - delta);
    }
    if (outCols > 0 && (int)(ptrdiff_t)outRows > 0) {
        result = (unsigned int *)srcBitmap;
        if (srcBitmap->bytesPerPixel == dstBitmap->bytesPerPixel) {
            dstRowSkip = (int)dstBitmap->stride - (int)dstBitmap->bytesPerPixel * outCols;
            srcStride = (int)srcBitmap->stride;
            dstCursor = (unsigned char *)(ptrdiff_t)((int)dstBitmap->bytesPerPixel * x + y * (int)dstBitmap->stride + (int)(ptrdiff_t)dstBitmap->pixels);
            srcCursor = (unsigned char *)(ptrdiff_t)((int)srcBitmap->bytesPerPixel * srcColSkip + (srcRowTrim + outCols - 1) * srcStride + (int)(ptrdiff_t)srcBitmap->pixels);
            bytesPerPixel = (int)dstBitmap->bytesPerPixel;
            result = (unsigned int *)(ptrdiff_t)(bytesPerPixel - 1);
            switch (bytesPerPixel) {
            case 1:
                rowsLeft1 = outRows;
                while (1) {
                    v6  = rowsLeft1;
                    result = (unsigned int *)((char *)rowsLeft1 - 1);
                    rowsLeft1 = (unsigned int *)((char *)rowsLeft1 - 1);
                    if (!v6) break;
                    colStart1 = srcCursor;
                    colsLeft1 = outCols;
                    while (colsLeft1--) {
                        *dstCursor++ = *srcCursor;
                        srcCursor   -= srcStride;
                    }
                    dstCursor += dstRowSkip;
                    srcCursor  = colStart1 + 1;
                }
                break;
            case 2:
                result = outRows;
                rowsLeft2    = outRows;
                while (1) {
                    v8  = rowsLeft2;
                    rowsLeft2 = (unsigned int *)((char *)rowsLeft2 - 1);
                    if (!v8) break;
                    colStart2 = srcCursor;
                    colsLeft2 = outCols;
                    while (colsLeft2--) {
                        *(unsigned short *)dstCursor = *(unsigned short *)srcCursor;
                        dstCursor += 2;
                        srcCursor -= srcStride;
                    }
                    result = (unsigned int *)&dstCursor[dstRowSkip];
                    dstCursor += dstRowSkip;
                    srcCursor  = colStart2 + 2;
                }
                break;
            case 3:
                rowsLeft3 = outRows;
                while (1) {
                    result = rowsLeft3;
                    rowsLeft3    = (unsigned int *)((char *)rowsLeft3 - 1);
                    if (!result) break;
                    colStart3 = srcCursor;
                    colsLeft3 = outCols;
                    while (colsLeft3--) {
                        *dstCursor       = *srcCursor;
                        dstCursor[1]     = srcCursor[1];
                        dstCursor[2]     = srcCursor[2];
                        dstCursor       += 3;
                        srcCursor       -= srcStride;
                    }
                    dstCursor += dstRowSkip;
                    srcCursor  = colStart3 + 3;
                }
                break;
            case 4:
                rowsLeft4 = outRows;
                while (1) {
                    v11    = rowsLeft4;
                    result = (unsigned int *)((char *)rowsLeft4 - 1);
                    rowsLeft4    = (unsigned int *)((char *)rowsLeft4 - 1);
                    if (!v11) break;
                    colStart4 = srcCursor;
                    colsLeft4 = outCols;
                    while (colsLeft4--) {
                        *(unsigned int *)dstCursor = *(unsigned int *)srcCursor;
                        dstCursor += 4;
                        srcCursor -= srcStride;
                    }
                    dstCursor += dstRowSkip;
                    srcCursor  = colStart4 + 4;
                }
                break;
            default:
                return (int)(ptrdiff_t)result;
            }
        }
    }
    return (int)(ptrdiff_t)result;
}

/* ------------------------------------------------------------------ */
/*  FlipHorizontal (0x532EFF)                                           */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_FlipHorizontal_532EFF(struct insane_bitmap *dstBitmap, struct rect_xywh *clipRect,
                                         int x, int y, struct insane_bitmap *srcBitmap) {
    unsigned char *result;
    unsigned char *v9;
    int            bytesPerPixel;
    int            dstRowSkip;
    unsigned char *dstCursor;
    unsigned char *srcCursor;
    unsigned char *rowsLeft1;
    unsigned char *rowsLeft2;
    unsigned char *rowsLeft3;
    unsigned char *rowsLeft4;
    int            colsLeft1;
    int            colsLeft2;
    int            colsLeft3;
    int            colsLeft4;
    int            srcRowAdvance;
    int            srcRow;
    int            srcCol;
    unsigned char *height;
    int            width;
    unsigned int   defaultRect[4];
    int            delta;

    if (!clipRect) {
        clipRect = (struct rect_xywh *)defaultRect;
        defaultRect[0] = 0;
        defaultRect[1] = 0;
        defaultRect[2] = dstBitmap->width;
        defaultRect[3] = dstBitmap->height;
    }
    srcCol = 0;
    srcRow = 0;
    width = (int)srcBitmap->width;
    height = (unsigned char *)(ptrdiff_t)srcBitmap->height;
    delta = clipRect->x - x;
    if (delta > 0) {
        srcCol  = delta;
        width -= delta;
        x  += delta;
    }
    delta = (int)clipRect->y - y;
    if (delta > 0) {
        srcRow  = delta;
        height -= delta;
        y  += delta;
    }
    if (width + x > (int)clipRect->width + clipRect->x) {
        width = (int)clipRect->width + clipRect->x - x;
    }
    result = &height[y];
    if ((int)(ptrdiff_t)&height[y] > (int)clipRect->height + (int)clipRect->y) {
        result = (unsigned char *)(ptrdiff_t)((int)clipRect->height + (int)clipRect->y - y);
        height    = result;
    }
    if (width > 0 && (int)(ptrdiff_t)height > 0) {
        result = (unsigned char *)dstBitmap;
        if (srcBitmap->bytesPerPixel == dstBitmap->bytesPerPixel) {
            dstRowSkip = (int)dstBitmap->stride - (int)dstBitmap->bytesPerPixel * width;
            srcRowAdvance = (int)srcBitmap->bytesPerPixel * width + (int)srcBitmap->stride;
            dstCursor = (unsigned char *)(ptrdiff_t)((int)dstBitmap->bytesPerPixel * x + y * (int)dstBitmap->stride + (int)(ptrdiff_t)dstBitmap->pixels);
            srcCursor = (unsigned char *)(ptrdiff_t)((int)srcBitmap->bytesPerPixel * (srcCol + width - 1) + srcRow * (int)srcBitmap->stride + (int)(ptrdiff_t)srcBitmap->pixels);
            bytesPerPixel = (int)dstBitmap->bytesPerPixel;
            result = (unsigned char *)(ptrdiff_t)(bytesPerPixel - 1);
            switch (bytesPerPixel) {
            case 1:
                rowsLeft1 = height;
                while (1) {
                    result = rowsLeft1--;
                    if (!result) break;
                    colsLeft1 = width;
                    while (colsLeft1--) *dstCursor++ = *srcCursor--;
                    dstCursor += dstRowSkip;
                    srcCursor += srcRowAdvance;
                }
                break;
            case 2:
                result = height;
                rowsLeft2    = height;
                while (rowsLeft2--) {
                    colsLeft2 = width;
                    while (colsLeft2--) {
                        *(unsigned short *)dstCursor = *(unsigned short *)srcCursor;
                        dstCursor += 2;
                        srcCursor -= 2;
                    }
                    dstCursor += dstRowSkip;
                    result = &srcCursor[srcRowAdvance];
                    srcCursor += srcRowAdvance;
                }
                break;
            case 3:
                rowsLeft3 = height;
                while (1) {
                    v9     = rowsLeft3;
                    result = --rowsLeft3;
                    if (!v9) break;
                    colsLeft3 = width;
                    while (colsLeft3--) {
                        *dstCursor   = *srcCursor;
                        dstCursor[1] = srcCursor[1];
                        dstCursor[2] = srcCursor[2];
                        dstCursor += 3;
                        srcCursor -= 3;
                    }
                    dstCursor += dstRowSkip;
                    srcCursor += srcRowAdvance;
                }
                break;
            case 4:
                rowsLeft4 = height;
                while (1) {
                    result = rowsLeft4--;
                    if (!result) break;
                    colsLeft4 = width;
                    while (colsLeft4--) {
                        *(unsigned int *)dstCursor = *(unsigned int *)srcCursor;
                        dstCursor += 4;
                        srcCursor -= 4;
                    }
                    dstCursor += dstRowSkip;
                    srcCursor += srcRowAdvance;
                }
                break;
            default:
                return (int)(ptrdiff_t)result;
            }
        }
    }
    return (int)(ptrdiff_t)result;
}

/* ------------------------------------------------------------------ */
/*  ARGB32toRGB555 (0x533DFC)                                           */
/* ------------------------------------------------------------------ */

void __cdecl bitmap_ARGB32toRGB555_533DFC(unsigned short *dst,
                                         const unsigned int *srcARGB, unsigned int count) {
    int            *dstCursor;
    unsigned short *srcCursor;
    int             pairCount;
    short           pixel0;
    int             pixel1;
    unsigned int    scratch = 0; /* EBX in the original; its incoming value never reaches the output */

    dstCursor = (int *)dst;
    srcCursor = (unsigned short *)srcARGB;
    pairCount = (int)(count >> 1);
    if (count & 1) {
        BM_LOBYTE(scratch) = (unsigned char)(((unsigned short)(*(unsigned short *)srcARGB & 0xF8F8u)) >> 8);
        BM_BYTE1(scratch)  = (unsigned char)(((unsigned char)(*(unsigned char *)srcARGB & 0xF8u)) >> 3);
        scratch *= 4;
        BM_LOBYTE(scratch) = (unsigned char)(((*(unsigned int *)srcARGB & 0xF8F8F8u) >> 19) | (unsigned char)scratch);
        *dst = (unsigned short)scratch;
        srcCursor = (unsigned short *)srcARGB + 2;
        dstCursor = (int *)(dst + 1);
    }
    do {
        BM_LOBYTE(scratch) = (unsigned char)(((unsigned short)(srcCursor[2] & 0xF8F8u)) >> 8);
        BM_LOBYTE(pixel0) = (char)(((unsigned short)(*srcCursor & 0xF8F8u)) >> 8);
        BM_BYTE1(scratch)  = (unsigned char)(((unsigned char)(srcCursor[2] & 0xF8u)) >> 3);
        BM_BYTE1(pixel0)  = (unsigned char)(((unsigned char)(*(unsigned char *)srcCursor & 0xF8u)) >> 3);
        pixel1 = (int)(4 * scratch);
        pixel0 = (short)(pixel0 * 4);
        BM_LOBYTE(pixel1) = (unsigned char)(((*((unsigned int *)srcCursor + 1) & 0xF8F8F8u) >> 19) | (unsigned char)pixel1);
        BM_LOBYTE(pixel0) = (char)(((*(unsigned int *)srcCursor & 0xF8F8F8u) >> 19) | (unsigned char)pixel0);
        scratch = (unsigned int)(pixel1 << 16);
        BM_LOWORD(scratch) = (unsigned short)pixel0;
        *dstCursor = (int)scratch;
        srcCursor += 4;
        ++dstCursor;
    } while (pairCount-- > 1);
}

/* ------------------------------------------------------------------ */
/*  RGB555toARGB32 (0x533E76)                                           */
/* ------------------------------------------------------------------ */

/** @brief Convert RGB555 entries to ARGB32.
 *  Quirk: the two scratch parameters of the decompiler output are never inputs; the port keeps them as locals. */
void __cdecl bitmap_RGB555toARGB32_533E76(unsigned int *dstARGB,
                                          const unsigned short *srcRGB555,
                                          unsigned int pixelCount) {
    unsigned int          *dstCursor;
    const unsigned short  *srcCursor;
    int                    pairCount;
    int                    pixelOdd;
    int                    pixel1;
    int                    pixel0;
    unsigned int           scratchEdx = 0;
    unsigned int           scratchEbx = 0;

    dstCursor = dstARGB;
    srcCursor = srcRGB555;
    pairCount = (int)(pixelCount >> 1);
    if (pixelCount & 1) {
        BM_LOBYTE(scratchEbx) = BM_HIBYTE_R(*srcRGB555);
        pixelOdd = (int)BM_ROR32(scratchEbx, 7);
        BM_BYTE1(pixelOdd)  = (unsigned char)(8 * *srcRGB555);
        BM_LOBYTE(pixelOdd) = (unsigned char)(*srcRGB555 >> 2);
        scratchEbx = BM_ROL32(pixelOdd, 8) | 0xFF070707u;
        *dstARGB = scratchEbx;
        srcCursor = srcRGB555 + 1;
        dstCursor = dstARGB + 1;
    }
    do {
        BM_LOBYTE(scratchEbx) = BM_HIBYTE_R(srcCursor[1]);
        BM_LOBYTE(scratchEdx) = BM_HIBYTE_R(*srcCursor);
        pixel1  = (int)BM_ROR32(scratchEbx, 7);
        pixel0 = (int)BM_ROR32(scratchEdx, 7);
        BM_BYTE1(pixel1)  = (unsigned char)(8 * srcCursor[1]);
        BM_BYTE1(pixel0) = (unsigned char)(8 * *srcCursor);
        BM_LOBYTE(pixel1)  = (unsigned char)(srcCursor[1] >> 2);
        BM_LOBYTE(pixel0) = (unsigned char)(*srcCursor >> 2);
        scratchEbx = BM_ROL32(pixel1,  8) | 0xFF070707u;
        scratchEdx = BM_ROL32(pixel0, 8) | 0xFF070707u;
        dstCursor[1] = scratchEbx;
        *dstCursor   = scratchEdx;
        srcCursor += 2;
        dstCursor += 2;
    } while (pairCount-- > 1);
}

/* ------------------------------------------------------------------ */
/*  ARGB32toRGB565 (0x533EFA)                                           */
/* ------------------------------------------------------------------ */

/** @brief Convert ARGB32 entries to RGB565 (not BGR565, as older notes had it). */
void __cdecl bitmap_ARGB32toRGB565_533EFA(unsigned short *dst,
                                          const unsigned int *srcARGB,
                                          unsigned int pixelCount) {
    unsigned short     *dstCursor;
    const unsigned int *srcCursor;
    int                 pairCount;
    short               pixel0;
    int                 pixel1;
    unsigned int        scratch = 0; /* EBX in the original; its incoming value never reaches the output */

    dstCursor = dst;
    srcCursor = srcARGB;
    pairCount = (int)(pixelCount >> 1);
    if (pixelCount & 1) {
        BM_LOBYTE(scratch) = (unsigned char)(((unsigned short)(*(unsigned short *)srcARGB & 0xFCF8u)) >> 8);
        BM_BYTE1(scratch)  = (unsigned char)(((unsigned char)(*(unsigned char *)srcARGB & 0xF8u)) >> 3);
        scratch *= 8;
        BM_LOBYTE(scratch) = (unsigned char)(((*srcARGB & 0xF8FCF8u) >> 19) | (unsigned char)scratch);
        *dst = (unsigned short)scratch;
        srcCursor = srcARGB + 1;
        dstCursor = dst + 1;
    }
    do {
        BM_LOBYTE(scratch) = (unsigned char)(((unsigned short)(srcCursor[1] & 0xFCF8u)) >> 8);
        BM_LOBYTE(pixel0)  = (char)(((unsigned short)(*(unsigned short *)srcCursor & 0xFCF8u)) >> 8);
        BM_BYTE1(scratch)  = (unsigned char)(((unsigned char)(srcCursor[1] & 0xF8u)) >> 3);
        BM_BYTE1(pixel0)   = (unsigned char)(((unsigned char)(*(unsigned char *)srcCursor & 0xF8u)) >> 3);
        pixel1 = (int)(8 * scratch);
        pixel0 = (short)(pixel0 * 8);
        BM_LOBYTE(pixel1) = (unsigned char)(((srcCursor[1] & 0xF8FCF8u) >> 19) | (unsigned char)pixel1);
        BM_LOBYTE(pixel0) = (char)(((*srcCursor & 0xF8FCF8u) >> 19) | (unsigned char)pixel0);
        scratch = (unsigned int)(pixel1 << 16);
        BM_LOWORD(scratch) = (unsigned short)pixel0;
        *(unsigned int *)dstCursor = scratch;
        srcCursor += 2;
        dstCursor += 2;
    } while (pairCount-- > 1);
}

/* ------------------------------------------------------------------ */
/*  RGB565toARGB32 (0x533F74)                                           */
/* ------------------------------------------------------------------ */

void __cdecl bitmap_RGB565toARGB32_533F74(unsigned int *dstARGB,
                                          const unsigned short *srcRGB565,
                                          unsigned int pixelCount) {
    unsigned int          *dstCursor;
    const unsigned short  *srcCursor;
    int                    pairCount;
    int                    pixelOdd;
    int                    pixel1;
    int                    pixel0;
    unsigned int           scratchEdx = 0;
    unsigned int           scratchEbx = 0;

    dstCursor = dstARGB;
    srcCursor = srcRGB565;
    pairCount = (int)(pixelCount >> 1);
    if (pixelCount & 1) {
        BM_LOBYTE(scratchEbx) = BM_HIBYTE_R(*srcRGB565);
        pixelOdd = (int)BM_ROR32(scratchEbx, 8);
        BM_BYTE1(pixelOdd)  = (unsigned char)(8 * *srcRGB565);
        BM_LOBYTE(pixelOdd) = (unsigned char)(*srcRGB565 >> 3);
        scratchEbx = BM_ROL32(pixelOdd, 8) | 0xFF070307u;
        *dstARGB = scratchEbx;
        srcCursor = srcRGB565 + 1;
        dstCursor = dstARGB + 1;
    }
    do {
        BM_LOBYTE(scratchEbx) = BM_HIBYTE_R(srcCursor[1]);
        BM_LOBYTE(scratchEdx) = BM_HIBYTE_R(*srcCursor);
        pixel1  = (int)BM_ROR32(scratchEbx, 8);
        pixel0 = (int)BM_ROR32(scratchEdx, 8);
        BM_BYTE1(pixel1)  = (unsigned char)(8 * srcCursor[1]);
        BM_BYTE1(pixel0) = (unsigned char)(8 * *srcCursor);
        BM_LOBYTE(pixel1)  = (unsigned char)(srcCursor[1] >> 3);
        BM_LOBYTE(pixel0) = (unsigned char)(*srcCursor >> 3);
        scratchEbx = BM_ROL32(pixel1,  8) | 0xFF070307u;
        scratchEdx = BM_ROL32(pixel0, 8) | 0xFF070307u;
        dstCursor[1] = scratchEbx;
        *dstCursor   = scratchEdx;
        srcCursor += 2;
        dstCursor += 2;
    } while (pairCount-- > 1);
}

/* ------------------------------------------------------------------ */
/*  ARGB32toBGR565 (0x533FF8)                                           */
/* ------------------------------------------------------------------ */

/**
 * writes BGR565.
 */
void __cdecl bitmap_ARGB32toBGR565_533FF8(unsigned short *dst, const unsigned int *srcARGB,
                                         unsigned int count) {
    unsigned int *dstCursor;
    unsigned int *srcCursor;
    int           pairCount;
    unsigned int  pixelOdd;
    unsigned int  pixel1;
    unsigned int  pixel0;
    unsigned int  packed;

    dstCursor = (unsigned int *)dst;
    srcCursor = (unsigned int *)srcARGB;
    pairCount = (int)(count >> 1);
    if (count & 1) {
        pixelOdd = *srcARGB >> 3;
        BM_LOWORD(pixelOdd) = (unsigned short)(2 * pixelOdd);
        BM_LOBYTE(pixelOdd) = (unsigned char)(4 * pixelOdd);
        BM_LOWORD(pixelOdd) = (unsigned short)(4 * pixelOdd);
        *(unsigned short *)dst = (unsigned short)(pixelOdd >> 5);
        srcCursor = (unsigned int *)srcARGB + 1;
        dstCursor = (unsigned int *)(dst + 1);
    }
    do {
        pixel1 = srcCursor[1] >> 3;
        pixel0 = *srcCursor >> 3;
        BM_LOWORD(pixel1) = (unsigned short)(2 * pixel1);
        BM_LOWORD(pixel0) = (unsigned short)(2 * pixel0);
        BM_LOBYTE(pixel1) = (unsigned char)(4 * pixel1);
        BM_LOBYTE(pixel0) = (unsigned char)(4 * pixel0);
        BM_LOWORD(pixel1) = (unsigned short)(4 * pixel1);
        BM_LOWORD(pixel0) = (unsigned short)(4 * pixel0);
        packed = (pixel1 >> 5) << 16;
        BM_LOWORD(packed) = (unsigned short)(pixel0 >> 5);
        *dstCursor = packed;
        srcCursor += 2;
        ++dstCursor;
    } while (pairCount-- > 1);
}

/* ------------------------------------------------------------------ */
/*  BGR565toARGB32 (0x534065)                                           */
/* ------------------------------------------------------------------ */

void __cdecl bitmap_BGR565toARGB32_534065(unsigned int *dstARGB,
                                          const unsigned short *srcBGR565,
                                          unsigned int pixelCount) {
    unsigned int         *dstCursor;
    const unsigned short *srcCursor;
    int                   pairCount;
    int                   pixelOdd;
    int                   pixel1;
    int                   pixel0;

    dstCursor = dstARGB;
    srcCursor = srcBGR565;
    pairCount = (int)(pixelCount >> 1);
    if (pixelCount & 1) {
        pixelOdd = 32 * *srcBGR565;
        BM_LOWORD(pixelOdd) = (unsigned short)((4 * *srcBGR565) & 0x1FFF);
        pixelOdd *= 2;
        BM_LOBYTE(pixelOdd) = (unsigned char)((unsigned char)pixelOdd >> 2);
        *dstARGB = (unsigned int)(4 * pixelOdd);
        srcCursor = srcBGR565 + 1;
        dstCursor = dstARGB + 1;
    }
    do {
        pixel1 = 32 * srcCursor[1];
        pixel0 = 32 * *srcCursor;
        BM_LOWORD(pixel1) = (unsigned short)((4 * srcCursor[1]) & 0x1FFF);
        BM_LOWORD(pixel0) = (unsigned short)((4 * *srcCursor) & 0x1FFF);
        pixel1 *= 2;
        pixel0 *= 2;
        BM_LOBYTE(pixel1) = (unsigned char)((unsigned char)pixel1 >> 2);
        BM_LOBYTE(pixel0) = (unsigned char)((unsigned char)pixel0 >> 2);
        dstCursor[1] = (unsigned int)(4 * pixel1);
        *dstCursor   = (unsigned int)(4 * pixel0);
        srcCursor += 2;
        dstCursor += 2;
    } while (pairCount-- > 1);
}

/* ------------------------------------------------------------------ */
/*  ConvertToARGB32 (0x52F874) -- big converter                       */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_ConvertToARGB32_52F874(const void *srcPixels,
                                            struct insane_bitmap *srcFormat,
                                            unsigned int pixelCount,
                                            void *palette, unsigned int *dstARGB) {
    void                 *srcPalette;
    unsigned int         *rgbaSrc4;
    unsigned int         *rgbaSrc3;
    unsigned short       *rgbaSrc2;
    char                  rgbaGMask;
    char                  rgbaAMask;
    char                  rgbaRLoss;
    char                  rgbaRShift;
    unsigned int          rgbaLeft2;
    unsigned int          rgbaLeft3;
    unsigned int          rgbaLeft4;
    char                  rgbaRMask;
    char                  rgbaBMask;
    char                  rgbaGShift;
    char                  rgbaBShift;
    char                  rgbaALoss;
    char                  rgbaAShift;
    char                  rgbaGLoss;
    unsigned int         *rgbaDst;
    unsigned char        *rgbaDst2;
    unsigned char        *rgbaDst3;
    unsigned char        *rgbaDst4;
    unsigned int          rgbaPix2;
    unsigned int          rgbaPix3;
    unsigned int          rgbaPix4;
    char                  rgbaBLoss;
    unsigned int         *rgbSrc4;
    unsigned int         *rgbSrc3;
    unsigned short       *rgbSrc2;
    char                  rgbGMask;
    char                  rgbRLoss;
    char                  rgbRShift;
    unsigned int          rgbLeft2;
    unsigned int          rgbLeft3;
    unsigned int          rgbLeft4;
    char                  rgbRMask;
    char                  rgbBMask;
    char                  rgbGShift;
    char                  rgbBShift;
    char                  rgbGLoss;
    unsigned int         *rgbDst;
    unsigned char        *rgbDst2;
    unsigned char        *rgbDst3;
    unsigned char        *rgbDst4;
    unsigned int          rgbPix2;
    unsigned int          rgbPix3;
    unsigned int          rgbPix4;
    char                  rgbBLoss;

    if (srcFormat->colorModel != 1 || srcFormat->bytesPerPixel != 2) {
        goto LABEL_59;
    }
    if (srcFormat->rShift == 10 && srcFormat->gShift == 5 && !srcFormat->bShift) {
        bitmap_RGB555toARGB32_533E76(dstARGB, (const unsigned short *)srcPixels, pixelCount);
        return 0;
    }
    if (!srcFormat->rShift && srcFormat->gShift == 5 && srcFormat->bShift == 11) {
        bitmap_BGR565toARGB32_534065(dstARGB, (const unsigned short *)srcPixels, pixelCount);
        return 0;
    }
    if (srcFormat->rShift == 11 && srcFormat->gShift == 5 && !srcFormat->bShift) {
        bitmap_RGB565toARGB32_533F74(dstARGB, (const unsigned short *)srcPixels, pixelCount);
        return 0;
    }
LABEL_59:
    if (srcFormat->colorModel) {
        if (srcFormat->colorModel == 1) {
            rgbDst    = dstARGB;
            rgbRMask    = (char)bitmap_ChannelMaskTable_635CB0[srcFormat->rSlot.rBits];
            rgbGMask    = (char)bitmap_ChannelMaskTable_635CB0[srcFormat->gSlot.gBits];
            rgbBMask    = (char)bitmap_ChannelMaskTable_635CB0[srcFormat->bBits];
            rgbRShift = (char)srcFormat->rShift;
            rgbGShift = (char)srcFormat->gShift;
            rgbBShift = (char)srcFormat->bShift;
            rgbRLoss  = (char)srcFormat->rLoss;
            rgbGLoss  = (char)srcFormat->gLoss;
            rgbBLoss  = (char)srcFormat->bLoss;
            switch (srcFormat->bytesPerPixel) {
            case 2:
                rgbSrc2 = (unsigned short *)srcPixels;
                rgbLeft2 = pixelCount;
                while (rgbLeft2--) {
                    rgbPix2 = *rgbSrc2++;
                    *(unsigned char *)rgbDst = (unsigned char)(rgbRMask & (rgbPix2 >> rgbRShift << rgbRLoss));
                    rgbDst2 = (unsigned char *)rgbDst + 1;
                    *rgbDst2++ = (unsigned char)(rgbGMask & (rgbPix2 >> rgbGShift << rgbGLoss));
                    *rgbDst2   = (unsigned char)(rgbBMask & (rgbPix2 >> rgbBShift << rgbBLoss));
                    rgbDst2[1] = 0xFFu;
                    rgbDst = (unsigned int *)(rgbDst2 + 2);
                }
                return 0;
            case 3:
                rgbSrc3 = (unsigned int *)srcPixels;
                rgbLeft3 = pixelCount;
                while (rgbLeft3--) {
                    rgbPix3 = *rgbSrc3 & 0xFFFFFFu;
                    rgbSrc3 = (unsigned int *)((char *)rgbSrc3 + 3);
                    *(unsigned char *)rgbDst = (unsigned char)(rgbRMask & (rgbPix3 >> rgbRShift << rgbRLoss));
                    rgbDst3 = (unsigned char *)rgbDst + 1;
                    *rgbDst3++ = (unsigned char)(rgbGMask & (rgbPix3 >> rgbGShift << rgbGLoss));
                    *rgbDst3   = (unsigned char)(rgbBMask & (rgbPix3 >> rgbBShift << rgbBLoss));
                    rgbDst3[1] = 0xFFu;
                    rgbDst = (unsigned int *)(rgbDst3 + 2);
                }
                return 0;
            case 4:
                rgbSrc4 = (unsigned int *)srcPixels;
                rgbLeft4 = pixelCount;
                while (rgbLeft4--) {
                    rgbPix4 = *rgbSrc4++;
                    *(unsigned char *)rgbDst = (unsigned char)(rgbRMask & (rgbPix4 >> rgbRShift << rgbRLoss));
                    rgbDst4 = (unsigned char *)rgbDst + 1;
                    *rgbDst4++ = (unsigned char)(rgbGMask & (rgbPix4 >> rgbGShift << rgbGLoss));
                    *rgbDst4   = (unsigned char)(rgbBMask & (rgbPix4 >> rgbBShift << rgbBLoss));
                    rgbDst4[1] = 0xFFu;
                    rgbDst = (unsigned int *)(rgbDst4 + 2);
                }
                return 0;
            default:
                return -1;
            }
        } else if (srcFormat->colorModel == 2) {
            rgbaDst    = dstARGB;
            rgbaRMask    = (char)bitmap_ChannelMaskTable_635CB0[srcFormat->rSlot.rBits];
            rgbaGMask    = (char)bitmap_ChannelMaskTable_635CB0[srcFormat->gSlot.gBits];
            rgbaBMask    = (char)bitmap_ChannelMaskTable_635CB0[srcFormat->bBits];
            rgbaAMask    = (char)bitmap_ChannelMaskTable_635CB0[srcFormat->aBits];
            rgbaRShift    = (char)srcFormat->rShift;
            rgbaGShift    = (char)srcFormat->gShift;
            rgbaBShift    = (char)srcFormat->bShift;
            rgbaAShift = (char)srcFormat->aShift;
            rgbaRLoss    = (char)srcFormat->rLoss;
            rgbaGLoss    = (char)srcFormat->gLoss;
            rgbaBLoss    = (char)srcFormat->bLoss;
            rgbaALoss  = (char)srcFormat->aLoss;
            switch (srcFormat->bytesPerPixel) {
            case 2:
                rgbaSrc2 = (unsigned short *)srcPixels;
                rgbaLeft2 = pixelCount;
                while (rgbaLeft2--) {
                    rgbaPix2 = *rgbaSrc2++;
                    *(unsigned char *)rgbaDst = (unsigned char)(rgbaRMask & (rgbaPix2 >> rgbaRShift << rgbaRLoss));
                    rgbaDst2 = (unsigned char *)rgbaDst + 1;
                    *rgbaDst2++ = (unsigned char)(rgbaGMask & (rgbaPix2 >> rgbaGShift << rgbaGLoss));
                    *rgbaDst2   = (unsigned char)(rgbaBMask & (rgbaPix2 >> rgbaBShift << rgbaBLoss));
                    rgbaDst2[1] = (unsigned char)(rgbaAMask & (rgbaPix2 >> rgbaAShift << rgbaALoss));
                    rgbaDst = (unsigned int *)(rgbaDst2 + 2);
                }
                return 0;
            case 3:
                rgbaSrc3 = (unsigned int *)srcPixels;
                rgbaLeft3 = pixelCount;
                while (rgbaLeft3--) {
                    rgbaPix3 = *rgbaSrc3 & 0xFFFFFFu;
                    rgbaSrc3 = (unsigned int *)((char *)rgbaSrc3 + 3);
                    *(unsigned char *)rgbaDst = (unsigned char)(rgbaRMask & (rgbaPix3 >> rgbaRShift << rgbaRLoss));
                    rgbaDst3 = (unsigned char *)rgbaDst + 1;
                    *rgbaDst3++ = (unsigned char)(rgbaGMask & (rgbaPix3 >> rgbaGShift << rgbaGLoss));
                    *rgbaDst3   = (unsigned char)(rgbaBMask & (rgbaPix3 >> rgbaBShift << rgbaBLoss));
                    rgbaDst3[1] = (unsigned char)(rgbaAMask & (rgbaPix3 >> rgbaAShift << rgbaALoss));
                    rgbaDst = (unsigned int *)(rgbaDst3 + 2);
                }
                return 0;
            case 4:
                rgbaSrc4 = (unsigned int *)srcPixels;
                rgbaLeft4 = pixelCount;
                while (rgbaLeft4--) {
                    rgbaPix4 = *rgbaSrc4++;
                    *(unsigned char *)rgbaDst = (unsigned char)(rgbaRMask & (rgbaPix4 >> rgbaRShift << rgbaRLoss));
                    rgbaDst4 = (unsigned char *)rgbaDst + 1;
                    *rgbaDst4++ = (unsigned char)(rgbaGMask & (rgbaPix4 >> rgbaGShift << rgbaGLoss));
                    *rgbaDst4   = (unsigned char)(rgbaBMask & (rgbaPix4 >> rgbaBShift << rgbaBLoss));
                    rgbaDst4[1] = (unsigned char)(rgbaAMask & (rgbaPix4 >> rgbaAShift << rgbaALoss));
                    rgbaDst = (unsigned int *)(rgbaDst4 + 2);
                }
                return 0;
            default:
                return -1;
            }
        } else {
            return -1;
        }
    } else {
        if (srcFormat->rSlot.palette) srcPalette = srcFormat->rSlot.palette;
        else                  srcPalette = palette;
        if (srcPalette) {
            bitmap_BlitPalette8_533CA4(dstARGB, (const unsigned char *)srcPixels,
                                       pixelCount, 4, srcPalette);
            return 0;
        } else {
            return -1;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  ConvertToARGB32_52F874 (0x533D46) -- 16bpp palette lookup helper   */
/* ------------------------------------------------------------------ */

void __cdecl bitmap_RemapIndices16_533D46(void *dst, const unsigned short *srcIndices,
                                          unsigned int pixelCount, int dstBytesPerPixel,
                                          const void *convTable) {
    unsigned char        *dstCursor = (unsigned char *)dst;
    const unsigned short *srcCursor = srcIndices;
    int                   remaining = (int)pixelCount;
    int                   pairsLeft;

    switch ((unsigned char)dstBytesPerPixel) {
    case 1:
        do {
            *dstCursor++ = ((const unsigned char *)convTable)[*srcCursor++];
        } while (remaining-- > 1);
        break;
    case 2:
        pairsLeft = (int)(pixelCount >> 1);
        if (pixelCount & 1) {
            *(unsigned short *)dstCursor = ((const unsigned short *)convTable)[*srcCursor++];
            dstCursor += 2;
        }
        do {
            unsigned short idx0 = srcCursor[0];
            unsigned short idx1 = srcCursor[1];
            srcCursor += 2;
            *(unsigned int *)dstCursor = (unsigned int)((const unsigned short *)convTable)[idx0]
                                       | ((unsigned int)((const unsigned short *)convTable)[idx1] << 16);
            dstCursor += 4;
        } while (pairsLeft-- > 1);
        break;
    case 3:
        do {
            *(unsigned int *)dstCursor = *(const unsigned int *)((const char *)convTable + 3u * *srcCursor++);
            dstCursor += 3;
        } while (remaining-- > 1);
        break;
    case 4:
        do {
            *(unsigned int *)dstCursor = ((const unsigned int *)convTable)[*srcCursor++];
            dstCursor += 4;
        } while (remaining-- > 1);
        break;
    default:
        break;
    }
}

/* ------------------------------------------------------------------ */
/*  ConvertFromARGB32 (0x53000E) -- main dst-format writer             */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_ConvertFromARGB32_53000E(void *dst,
                                            struct insane_bitmap *dstBitmap,
                                            unsigned int count, void *palette,
                                            const void *srcARGB) {
    int            *rgbaDst4;
    int            *rgbaDst3;
    unsigned short *rgbaDst3Hi;
    unsigned int    rgbaPix3;
    int            *rgbaDst2;
    char            rgbaGMask;
    char            rgbaAMask;
    unsigned char  *rgbaSrc;
    char            rgbaRLoss;
    char            rgbaRShift;
    unsigned int    rgbaLeft2;
    unsigned int    rgbaLeft3;
    unsigned int    rgbaLeft4;
    char            rgbaRMask;
    char            rgbaBMask;
    char            rgbaGShift;
    char            rgbaBShift;
    char            rgbaALoss;
    char            rgbaAShift;
    char            rgbaGLoss;
    char            rgbaBLoss;
    int            *rgbDst4;
    int            *rgbDst3;
    unsigned short *rgbDst3Hi;
    unsigned int    rgbPix3;
    int            *rgbDst2;
    int            *rgbDst1;
    char            rgbGMask;
    unsigned char  *rgbSrc;
    char            rgbRLoss;
    char            rgbRShift;
    unsigned int    rgbLeft1;
    unsigned int    rgbLeft2;
    unsigned int    rgbLeft3;
    unsigned int    rgbLeft4;
    char            rgbRMask;
    char            rgbBMask;
    char            rgbGShift;
    char            rgbBShift;
    char            rgbGLoss;
    char            rgbBLoss;
    (void)palette;

    if (dstBitmap->colorModel == 1 && dstBitmap->bytesPerPixel == 2) {
        if (dstBitmap->rShift == 10 && dstBitmap->gShift == 5 && !dstBitmap->bShift) {
            bitmap_ARGB32toRGB555_533DFC((unsigned short *)dst, (const unsigned int *)srcARGB, count);
            return 0;
        }
        if (!dstBitmap->rShift && dstBitmap->gShift == 5 && dstBitmap->bShift == 11) {
            bitmap_ARGB32toBGR565_533FF8((unsigned short *)dst, (const unsigned int *)srcARGB, count);
            return 0;
        }
        if (dstBitmap->rShift == 11 && dstBitmap->gShift == 5 && !dstBitmap->bShift) {
            bitmap_ARGB32toRGB565_533EFA((unsigned short *)dst,
                                         (const unsigned int *)srcARGB, count);
            return 0;
        }
    }
    if (dstBitmap->colorModel == 1) {
        rgbSrc    = (unsigned char *)srcARGB;
        rgbRMask    = (char)bitmap_ChannelMaskTable_635CB0[dstBitmap->rSlot.rBits];
        rgbGMask    = (char)bitmap_ChannelMaskTable_635CB0[dstBitmap->gSlot.gBits];
        rgbBMask    = (char)bitmap_ChannelMaskTable_635CB0[dstBitmap->bBits];
        rgbRShift = (char)dstBitmap->rShift;
        rgbGShift = (char)dstBitmap->gShift;
        rgbBShift = (char)dstBitmap->bShift;
        rgbRLoss  = (char)dstBitmap->rLoss;
        rgbGLoss  = (char)dstBitmap->gLoss;
        rgbBLoss  = (char)dstBitmap->bLoss;
        switch (dstBitmap->bytesPerPixel) {
        case 1:
            rgbDst1 = dst;
            rgbLeft1 = count;
            while (rgbLeft1--) {
                *(unsigned char *)rgbDst1 = (unsigned char)(
                      ((unsigned char)(rgbBMask & rgbSrc[2]) << rgbBShift >> rgbBLoss)
                    | ((unsigned char)(rgbGMask & rgbSrc[1]) << rgbGShift >> rgbGLoss)
                    | ((unsigned char)(rgbRMask & *rgbSrc)   << rgbRShift >> rgbRLoss));
                rgbDst1 = (int *)((char *)rgbDst1 + 1);
                rgbSrc += 4;
            }
            break;
        case 2:
            rgbDst2 = dst;
            rgbLeft2 = count;
            while (rgbLeft2--) {
                *(unsigned short *)rgbDst2 = (unsigned short)(
                      ((unsigned char)(rgbBMask & rgbSrc[2]) << rgbBShift >> rgbBLoss)
                    | ((unsigned char)(rgbGMask & rgbSrc[1]) << rgbGShift >> rgbGLoss)
                    | ((unsigned char)(rgbRMask & *rgbSrc)   << rgbRShift >> rgbRLoss));
                rgbDst2 = (int *)((char *)rgbDst2 + 2);
                rgbSrc += 4;
            }
            break;
        case 3:
            rgbDst3 = dst;
            rgbLeft3 = count;
            while (rgbLeft3--) {
                rgbPix3 = ((unsigned int)((unsigned char)(rgbBMask & rgbSrc[2]) << rgbBShift) >> rgbBLoss)
                    | ((unsigned int)((unsigned char)(rgbGMask & rgbSrc[1]) << rgbGShift) >> rgbGLoss)
                    | ((unsigned int)((unsigned char)(rgbRMask & *rgbSrc)   << rgbRShift) >> rgbRLoss);
                rgbSrc += 4;
                *(unsigned char *)rgbDst3 = (unsigned char)rgbPix3;
                rgbDst3Hi = (unsigned short *)((char *)rgbDst3 + 1);
                *rgbDst3Hi = *(unsigned short *)((char *)&rgbPix3 + 1);
                rgbDst3 = (int *)(rgbDst3Hi + 1);
            }
            break;
        case 4:
            rgbDst4 = dst;
            rgbLeft4 = count;
            while (rgbLeft4--) {
                *rgbDst4++ =
                      (int)(((unsigned int)((unsigned char)(rgbBMask & rgbSrc[2]) << rgbBShift) >> rgbBLoss)
                    | ((unsigned int)((unsigned char)(rgbGMask & rgbSrc[1]) << rgbGShift) >> rgbGLoss)
                    | ((unsigned int)((unsigned char)(rgbRMask & *rgbSrc)   << rgbRShift) >> rgbRLoss));
                rgbSrc += 4;
            }
            break;
        default:
            return -1;
        }
        return 0;
    } else if (dstBitmap->colorModel == 2) {
        rgbaSrc    = (unsigned char *)srcARGB;
        rgbaRMask    = (char)bitmap_ChannelMaskTable_635CB0[dstBitmap->rSlot.rBits];
        rgbaGMask    = (char)bitmap_ChannelMaskTable_635CB0[dstBitmap->gSlot.gBits];
        rgbaBMask    = (char)bitmap_ChannelMaskTable_635CB0[dstBitmap->bBits];
        rgbaAMask    = (char)bitmap_ChannelMaskTable_635CB0[dstBitmap->aBits];
        rgbaRShift    = (char)dstBitmap->rShift;
        rgbaGShift    = (char)dstBitmap->gShift;
        rgbaBShift    = (char)dstBitmap->bShift;
        rgbaAShift = (char)dstBitmap->aShift;
        rgbaRLoss    = (char)dstBitmap->rLoss;
        rgbaGLoss    = (char)dstBitmap->gLoss;
        rgbaBLoss    = (char)dstBitmap->bLoss;
        rgbaALoss  = (char)dstBitmap->aLoss;
        switch (dstBitmap->bytesPerPixel) {
        case 2:
            rgbaDst2 = dst;
            rgbaLeft2 = count;
            while (rgbaLeft2--) {
                *(unsigned short *)rgbaDst2 = (unsigned short)(
                      ((unsigned char)(rgbaAMask & rgbaSrc[3]) << rgbaAShift >> rgbaALoss)
                    | ((unsigned char)(rgbaBMask & rgbaSrc[2]) << rgbaBShift    >> rgbaBLoss)
                    | ((unsigned char)(rgbaGMask & rgbaSrc[1]) << rgbaGShift    >> rgbaGLoss)
                    | ((unsigned char)(rgbaRMask & *rgbaSrc)   << rgbaRShift    >> rgbaRLoss));
                rgbaDst2 = (int *)((char *)rgbaDst2 + 2);
                rgbaSrc += 4;
            }
            break;
        case 3:
            rgbaDst3 = dst;
            rgbaLeft3 = count;
            while (rgbaLeft3--) {
                rgbaPix3 = ((unsigned int)((unsigned char)(rgbaAMask & rgbaSrc[3]) << rgbaAShift) >> rgbaALoss)
                    | ((unsigned int)((unsigned char)(rgbaBMask & rgbaSrc[2]) << rgbaBShift)    >> rgbaBLoss)
                    | ((unsigned int)((unsigned char)(rgbaGMask & rgbaSrc[1]) << rgbaGShift)    >> rgbaGLoss)
                    | ((unsigned int)((unsigned char)(rgbaRMask & *rgbaSrc)   << rgbaRShift)    >> rgbaRLoss);
                rgbaSrc += 4;
                *(unsigned char *)rgbaDst3 = (unsigned char)rgbaPix3;
                rgbaDst3Hi = (unsigned short *)((char *)rgbaDst3 + 1);
                *rgbaDst3Hi = *(unsigned short *)((char *)&rgbaPix3 + 1);
                rgbaDst3 = (int *)(rgbaDst3Hi + 1);
            }
            break;
        case 4:
            rgbaDst4 = dst;
            rgbaLeft4 = count;
            while (rgbaLeft4--) {
                *rgbaDst4++ = (int)(
                      ((unsigned int)((unsigned char)(rgbaAMask & rgbaSrc[3]) << rgbaAShift) >> rgbaALoss)
                    | ((unsigned int)((unsigned char)(rgbaBMask & rgbaSrc[2]) << rgbaBShift)    >> rgbaBLoss)
                    | ((unsigned int)((unsigned char)(rgbaGMask & rgbaSrc[1]) << rgbaGShift)    >> rgbaGLoss)
                    | ((unsigned int)((unsigned char)(rgbaRMask & *rgbaSrc)   << rgbaRShift)    >> rgbaRLoss));
                rgbaSrc += 4;
            }
            break;
        default:
            return -1;
        }
        return 0;
    } else {
        return -1;
    }
}
