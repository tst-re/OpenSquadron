/**
 * @file insane_bitmap_blit.c
 * @brief INSANE Bitmap module -- blit, composite, scale, and mask
 *        scanline primitives (milestone 4.4c).
 *
 * Ports 18 functions from BITMAP.C:
 *
 *   Blit family (9):  BlitUp, BlitDefault, Blit, BlitRow, BlitMasked,
 *                     BlitPalette8, CopyRect, ScaleBlit, ScaleBlitPalette
 *   Composite (5):    Composite, Composite16to16, Composite8to16,
 *                     Composite8to8, AccumulateArea
 *   Scanline helpers (4): sub_53370D, sub_533A05, sub_533A3A, sub_5340D0
 *
 * The EBX value the original passes to the @c __usercall functions is
 * never read (it only passes through to the converters, which use EBX as
 * a scratch register), so the port has no parameter for it.
 *
 * The cross-TU ARGB32 conversion helpers (@c ConvertToARGB32 +
 * @c ConvertFromARGB32) are still stubbed in 4.4b's @c _bitmap_draw.c;
 * 4.4d replaces those stubs with the real bodies.
 *
 * !!! DATA-FLOW WARNING -- blit family (BlitUp / BlitDefault / BlitRow /
 * CopyRect) !!!
 *
 * The decompiler named the two bitmap/pixel parameters @c srcBitmap / @c dstBitmap (and
 * @c srcPixels / @c dstPixels) INVERTED relative to the actual data flow.
 * These functions READ from the @c dstBitmap / param-6 side and WRITE to the
 * @c srcBitmap / param-2 side. The decompiler names are kept verbatim for 1:1 decomp
 * traceability -- do NOT "fix" them by swapping. When editing a blit body,
 * verify the write target: the @c memcpy / @c BlitRow output must land in the
 * param-2 (@c src*) buffer, reading from param-6 (@c dst*).
 *
 * History: a prior port swapped @ref bitmap_CopyRect_5307C0's @c memcpy args
 * (wrote param-6 instead of param-2), which made every SAME-FORMAT blit run
 * backwards. That corrupted the imagebank decode cache (CacheConvertFrame
 * overwrote the decoded frame with an uninitialised buffer) and left ALL
 * loaded-image content -- menu button/panel textures, the cursor sprite copy --
 * rendering as a flat colour. Procedural draws bypass the blit convert chain,
 * so they worked -- masking the bug as "untextured outlines". Fixed 2026-07-02.
 */

#include <stddef.h>
#include <string.h>

#include "insane/bitmap.h"

#include "internal/insane_bitmap_internal.h"

/* ------------------------------------------------------------------ */
/*  Byte / word aliasing helpers (mirrors _bitmap_draw.c).             */
/* ------------------------------------------------------------------ */

#define BM_LOBYTE(v)  (*((unsigned char  *)&(v) + 0))
#define BM_BYTE1(v)   (*((unsigned char  *)&(v) + 1))
#define BM_BYTE2(v)   (*((unsigned char  *)&(v) + 2))
#define BM_BYTE3(v)   (*((unsigned char  *)&(v) + 3))
#define BM_LOWORD(v)  (*((unsigned short *)&(v) + 0))
#define BM_HIWORD(v)  (*((unsigned short *)&(v) + 1))

#define BM_HIBYTE_R(v) ((unsigned char)(((v) >> 8) & 0xFFu))

/* ------------------------------------------------------------------ */
/*  TU-owned globals.                                                   */
/* ------------------------------------------------------------------ */

int          bitmap_MaskedDepth_6C5298;
unsigned int bitmap_MaskedScratch_6C2A98[2560];

/* ------------------------------------------------------------------ */
/*  CopyRect (0x5307C0) -- memcpy-per-row rectangle copy.               */
/* ------------------------------------------------------------------ */

char *__cdecl bitmap_CopyRect_5307C0(void *dstPixels, void *srcPixels,
                                     int dstX, int dstY, int srcX, int srcY,
                                     unsigned int width, int height,
                                     int dstStride, int srcStride) {
    char *result;
    char *dstRowPtr;
    char *srcRowPtr;

    dstRowPtr = (char *)dstPixels + dstX + dstY * dstStride;
    result    = (char *)srcPixels + srcX + srcY * srcStride;
    srcRowPtr = result;
    while (height > 0) {
        /* memcpy_lib_sub_5506D0(dst, src, size): the first pointer is written.
         * A prior port had these two arguments swapped, which made the
         * same-format blit run backwards (loaded images stayed blank). */
        memcpy(dstRowPtr, srcRowPtr, (size_t)width);
        result = &dstRowPtr[dstStride];
        dstRowPtr += dstStride;
        srcRowPtr += srcStride;
        --height;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  BlitUp (0x52EA80) -- thin wrapper over BlitDefault.                 */
/* ------------------------------------------------------------------ */

struct insane_bitmap *__cdecl bitmap_BlitUp_52EA80(struct insane_bitmap *dstBitmap,
                                                   struct rect_xywh *clipRect,
                                                   int x, int y,
                                                   struct insane_bitmap *srcBitmap,
                                                   unsigned short *palette) {
    return bitmap_BlitDefault_52EAA7(dstBitmap, clipRect, x, y,
                                     srcBitmap, palette, NULL);
}

/* ------------------------------------------------------------------ */
/*  BlitDefault (0x52EAA7)                                              */
/* ------------------------------------------------------------------ */

struct insane_bitmap *__cdecl bitmap_BlitDefault_52EAA7(struct insane_bitmap *dstBitmap,
                                                        struct rect_xywh *clipRect,
                                                        int x, int y,
                                                        struct insane_bitmap *srcBitmap,
                                                        unsigned short *palette,
                                                        int *convTable) {
    struct insane_bitmap *result;
    char                 *dstPixels;
    char                 *srcPixels;
    int                   rowsLeft;
    int                   srcRow;
    int                   srcCol;
    int                   height;
    int                   pixelCount;
    struct rect_xywh    rect;
    int                   delta;
    int                   convBuf[256];

    if (!clipRect) {
        clipRect    = &rect;
        rect.x      = 0;
        rect.y      = 0;
        rect.width  = dstBitmap->width;
        rect.height = dstBitmap->height;
    }
    srcCol     = 0;
    srcRow     = 0;
    pixelCount = srcBitmap->width;
    height     = srcBitmap->height;
    delta      = clipRect->x - x;
    if (delta > 0) {
        srcCol      = delta;
        pixelCount -= delta;
        x          += delta;
    }
    delta = clipRect->y - y;
    if (delta > 0) {
        srcRow  = delta;
        height -= delta;
        y      += delta;
    }
    if (pixelCount + x > clipRect->width + clipRect->x) {
        pixelCount = clipRect->width + clipRect->x - x;
    }
    result = (struct insane_bitmap *)(ptrdiff_t)(height + y);
    if (height + y > clipRect->height + clipRect->y) {
        result = (struct insane_bitmap *)(ptrdiff_t)(clipRect->height + clipRect->y - y);
        height = (int)(ptrdiff_t)result;
    }
    if (pixelCount > 0 && height > 0) {
        dstPixels = (char *)dstBitmap->pixels + y * dstBitmap->stride + dstBitmap->bytesPerPixel * x;
        srcPixels = (char *)srcBitmap->pixels + srcRow * srcBitmap->stride + srcBitmap->bytesPerPixel * srcCol;
        if (srcBitmap->bitsPerPixel == dstBitmap->bitsPerPixel
         && srcBitmap->colorModel  == dstBitmap->colorModel
         && ((srcBitmap->colorModel != 1 && srcBitmap->colorModel != 2)
             || (srcBitmap->rShift == dstBitmap->rShift
              && srcBitmap->gShift == dstBitmap->gShift
              && srcBitmap->bShift == dstBitmap->bShift))) {
            return (struct insane_bitmap *)bitmap_CopyRect_5307C0(
                    dstPixels, srcPixels, 0, 0, 0, 0,
                    (unsigned int)(dstBitmap->bytesPerPixel * pixelCount),
                    height, dstBitmap->stride, srcBitmap->stride);
        } else {
            if (!convTable && srcBitmap->bytesPerPixel == 1) {
                bitmap_BuildConvTable_52F520(srcBitmap, dstBitmap, convBuf, palette);
                convTable = convBuf;
            }
            rowsLeft = height;
            while (1) {
                result = (struct insane_bitmap *)(ptrdiff_t)rowsLeft;
                rowsLeft--;
                if (!result) break;
                result = (struct insane_bitmap *)(ptrdiff_t)bitmap_BlitRow_52F592((unsigned short *)srcPixels, srcBitmap, pixelCount, palette,
                        (int *)dstPixels, dstBitmap, convTable);
                if (result) break;
                dstPixels += dstBitmap->stride;
                srcPixels += srcBitmap->stride;
            }
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  Composite (0x52EE70)                                                */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_Composite_52EE70(struct insane_bitmap *dstBitmap,
                                    struct rect_xywh *clipRect,
                                    int dstX, int dstY,
                                    struct insane_bitmap *srcBitmap,
                                    void *palette, unsigned short alpha) {
    int                 result;
    void               *palette16;
    void               *palette8to16;
    void               *palette8to8;
    int                 dstIndexed8;
    int                 srcIndexed8;
    char               *dstPixels;
    char               *srcPixels;
    int                 srcRow;
    int                 srcCol;
    int                 height;
    int                 width;
    unsigned int        defaultRect[4];
    int                 delta;
    (void)delta;

    result = alpha;
    if (alpha) {
        if (++bitmap_depth_6BEE88 < 2) {
            if (!clipRect) {
                clipRect   = (struct rect_xywh *)defaultRect;
                defaultRect[0]     = 0;
                defaultRect[1]     = 0;
                defaultRect[2]     = (unsigned int)dstBitmap->width;
                defaultRect[3]     = (unsigned int)dstBitmap->height;
            }
            srcCol    = 0;
            srcRow    = 0;
            width  = srcBitmap->width;
            height = srcBitmap->height;
            delta    = clipRect->x - dstX;
            if (delta > 0) {
                srcCol    = delta;
                width -= delta;
                dstX  += delta;
            }
            delta = clipRect->y - dstY;
            if (delta > 0) {
                srcRow     = delta;
                height -= delta;
                dstY   += delta;
            }
            if (width + dstX > clipRect->width + clipRect->x) {
                width = clipRect->width + clipRect->x - dstX;
            }
            if (height + dstY > clipRect->height + clipRect->y) {
                height = clipRect->height + clipRect->y - dstY;
            }
            if (width > 0 && height > 0) {
                srcIndexed8       = !srcBitmap->colorModel && srcBitmap->bytesPerPixel == 1;
                dstIndexed8       = !dstBitmap->colorModel && dstBitmap->bytesPerPixel == 1;
                dstPixels = (char *)dstBitmap->pixels + dstY * dstBitmap->stride
                            + dstBitmap->bytesPerPixel * dstX;
                srcPixels = (char *)srcBitmap->pixels + srcRow * srcBitmap->stride
                            + srcBitmap->bytesPerPixel * srcCol;
                if (srcIndexed8 && dstIndexed8) {
                    if (srcBitmap->rSlot.palette) palette8to8 = srcBitmap->rSlot.palette;
                    else                  palette8to8 = palette;
                    bitmap_Composite8to8_52F463(dstPixels, dstBitmap,
                                                srcPixels, srcBitmap,
                                                palette8to8, width, height);
                } else if (srcIndexed8) {
                    if (srcBitmap->rSlot.palette) palette8to16 = srcBitmap->rSlot.palette;
                    else                  palette8to16 = palette;
                    bitmap_Composite8to16_52F432((unsigned short *)dstPixels, dstBitmap,
                                                 (unsigned short *)srcPixels, srcBitmap,
                                                 palette8to16, (unsigned int)width, height,
                                                 alpha, bitmap_depth_6BEE88);
                } else {
                    if (srcBitmap->rSlot.palette) palette16 = srcBitmap->rSlot.palette;
                    else                  palette16 = palette;
                    bitmap_Composite16to16_52F151((unsigned short *)dstPixels, dstBitmap,
                                                  (unsigned short *)srcPixels, srcBitmap,
                                                  palette16, (unsigned int)width, height,
                                                  alpha, bitmap_depth_6BEE88);
                }
            }
        }
        return --bitmap_depth_6BEE88;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  Composite16to16 (0x52F151)                                          */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_Composite16to16_52F151(unsigned short *dstPixels,
                                          struct insane_bitmap *dstFormat,
                                          unsigned short *srcPixels,
                                          struct insane_bitmap *srcFormat,
                                          void *palette, unsigned int width,
                                          int height, int globalAlpha, int depth) {
    int            v10;
    int            result;
    int            dstIsNative;
    int            srcIsNative;
    unsigned char *alphaTab;
    unsigned char *invAlphaTab;
    unsigned char *alphaRow;
    unsigned int   pixelsLeft;
    unsigned int  *dstCursor;
    unsigned int  *srcCursor;
    int            blendAlpha;
    unsigned int  *srcARGBBuf    = NULL;
    unsigned int  *dstARGBBuf = NULL;
    unsigned int   ebx;

    srcIsNative = srcFormat->colorModel == 2
       && srcFormat->bytesPerPixel == 4
       && !srcFormat->rShift
       && srcFormat->gShift == 8
       && srcFormat->bShift == 16;
    dstIsNative = dstFormat->colorModel == 2
       && dstFormat->bytesPerPixel == 4
       && !dstFormat->rShift
       && dstFormat->gShift == 8
       && dstFormat->bShift == 16;
    if (!srcIsNative) srcARGBBuf    = &bitmap_SrcARGB_6B9E88[2 * depth];
    if (!dstIsNative) dstARGBBuf = &bitmap_DstARGB_6BC688[2 * depth];
    result = 0;
    while (1) {
        v10    = height;
        result = --height;
        if (!v10) break;
        alphaRow = bitmap_AlphaLUT_5C27F0[globalAlpha];
        if (srcIsNative) {
            srcARGBBuf = (unsigned int *)srcPixels;
        } else {
            result = bitmap_ConvertToARGB32_52F874(srcPixels, srcFormat,
                                                     width, palette, srcARGBBuf);
            if (result) return result;
        }
        if (dstIsNative) {
            dstARGBBuf = (unsigned int *)dstPixels;
        } else {
            result = bitmap_ConvertToARGB32_52F874(dstPixels, dstFormat,
                                                     width, palette, dstARGBBuf);
            if (result) return result;
        }
        srcCursor = srcARGBBuf;
        dstCursor = dstARGBBuf;
        pixelsLeft = width;
        while (pixelsLeft--) {
            if (*((unsigned char *)srcCursor + 3)) {
                blendAlpha = alphaRow[*((unsigned char *)srcCursor + 3)];
                if ((unsigned int)blendAlpha < 0xF0) {
                    if (alphaRow[*((unsigned char *)srcCursor + 3)] > 5u) {
                        alphaTab = bitmap_AlphaLUT_5C27F0[blendAlpha];
                        invAlphaTab = bitmap_AlphaLUT_5C27F0[255 - blendAlpha];
                        if (*((unsigned char *)dstCursor + 3) > blendAlpha) {
                            BM_LOBYTE(blendAlpha) = *((unsigned char *)dstCursor + 3);
                        }
                        ebx = (unsigned int)(unsigned char)(invAlphaTab[*((unsigned char *)dstCursor + 2)]
                                                            + alphaTab[*((unsigned char *)srcCursor + 2)]) << 16;
                        *dstCursor = ((unsigned int)(unsigned char)blendAlpha << 24)
                             | ebx
                             | ((unsigned int)(unsigned char)(invAlphaTab[*((unsigned char *)dstCursor + 1)]
                                                              + alphaTab[*((unsigned char *)srcCursor + 1)]) << 8)
                             | (unsigned int)(unsigned char)(invAlphaTab[*(unsigned char *)dstCursor]
                                                             + alphaTab[*(unsigned char *)srcCursor]);
                    }
                } else {
                    *dstCursor = *srcCursor;
                }
            }
            ++srcCursor;
            ++dstCursor;
        }
        if (!dstIsNative) {
            result = bitmap_ConvertFromARGB32_53000E((int *)dstPixels, dstFormat,
                                                     width, palette,
                                                     (unsigned short *)dstARGBBuf);
            if (result) break;
        }
        dstPixels = (unsigned short *)((char *)dstPixels + dstFormat->stride);
        srcPixels = (unsigned short *)((char *)srcPixels + srcFormat->stride);
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  Composite8to16 (0x52F432) -- wrapper.                               */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_Composite8to16_52F432(unsigned short *dstPixels,
                                         struct insane_bitmap *dstFormat,
                                         unsigned short *srcPixels,
                                         struct insane_bitmap *srcFormat,
                                         void *palette, unsigned int width,
                                         int height, int globalAlpha, int depth) {
    return bitmap_Composite16to16_52F151(dstPixels, dstFormat, srcPixels, srcFormat,
                                         palette, width, height, globalAlpha, depth);
}

/* ------------------------------------------------------------------ */
/*  Composite8to8 (0x52F463)                                            */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_Composite8to8_52F463(char *dstPixels,
                                        struct insane_bitmap *dstBitmap,
                                        char *srcPixels,
                                        struct insane_bitmap *srcBitmap,
                                        void *palette, int width, int height) {
    int   result;
    int   rowsLeft;
    int   colsLeft;
    char *dstCursor;
    char *srcCursor;

    result = height;
    rowsLeft    = height;
    while (rowsLeft--) {
        dstCursor = dstPixels;
        srcCursor = srcPixels;
        colsLeft = width;
        while (colsLeft--) {
            if ((*((unsigned char *)palette + 4 * (unsigned char)*srcCursor + 3) & 0x80) != 0) {
                *dstCursor = *srcCursor;
            }
            ++dstCursor;
            ++srcCursor;
        }
        dstPixels += dstBitmap->stride;
        result     = (int)(ptrdiff_t)srcBitmap;
        srcPixels += srcBitmap->stride;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  BuildConvTable (0x52F520)                                           */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_BuildConvTable_52F520(struct insane_bitmap *srcBitmap,
                                         struct insane_bitmap *dstBitmap, void *outTable,
                                         unsigned short *fallbackPalette) {
    unsigned short *palette;

    if (srcBitmap->colorModel || srcBitmap->bytesPerPixel != 1 || !dstBitmap->colorModel) {
        return -1;
    }
    if (srcBitmap->rSlot.palette) palette = (unsigned short *)srcBitmap->rSlot.palette;
    else                  palette = fallbackPalette;
    if (!palette) return -1;
    bitmap_ConvertFromARGB32_53000E(outTable, dstBitmap, 0x100u, 0, palette);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Row copy helper (port-only copy of rogueMemory_Copy_4EA239).       */
/* ------------------------------------------------------------------ */

/**
 * @brief Forward byte copy with x87 bulk blocks, used by the same-format
 *        path of @ref bitmap_BlitRow_52F592.
 *
 * Port-only copy of rogueMemory_Copy_4EA239 (the only caller of that function
 * in the original is bitmap_BlitRow_52F592). insane sits below rogue in the
 * library layering, so it cannot call it; the body is duplicated instead of
 * replaced by memcpy because the x87 pair is observable: FLD m64 quiets a
 * signaling-NaN block (sets bit 3 of the byte at offset 6), which turns an
 * ARGB32 pixel pair with alpha 0xFF and red 0xF0..0xF7 into a different pixel.
 * Head fixups of 1, 2 and 4 bytes align dst to 8, then 8-byte FPU blocks, then a
 * 4, 2, 1 byte tail. Not memmove: an overlapping dst above src is corrupted.
 * Keep in sync with rogueMemory_Copy_4EA239.
 *
 * @param dst   Destination.
 * @param src   Source.
 * @param size  Byte count; zero or negative copies nothing.
 */
void __cdecl bitmap_CopyRowBytes(void *dst, const void *src, int size) {
    int            bytesLeft;
    unsigned char *srcCursor;
    unsigned char *dstCursor;
    unsigned char *alignedEnd;

    bytesLeft = size;
    srcCursor = (unsigned char *)src;
    dstCursor = (unsigned char *)dst;
    if (size > 0) {
        if (((unsigned char)(uintptr_t)dst & 1) != 0) {
            *(unsigned char *)dst = *(const unsigned char *)src;
            bytesLeft = size - 1;
            srcCursor = (unsigned char *)src + 1;
            dstCursor = (unsigned char *)dst + 1;
        }
        if (bytesLeft >= 2) {
            if (((unsigned char)(uintptr_t)dstCursor & 3) != 0) {
                *(unsigned short *)dstCursor = *(unsigned short *)srcCursor;
                srcCursor += 2;
                dstCursor += 2;
                bytesLeft -= 2;
            }
            if (bytesLeft >= 4) {
                if (((unsigned char)(uintptr_t)dstCursor & 7) != 0) {
                    *(unsigned int *)dstCursor = *(unsigned int *)srcCursor;
                    dstCursor += 4;
                    srcCursor += 4;
                    bytesLeft -= 4;
                }
                if (bytesLeft >= 8) {
                    alignedEnd = (unsigned char *)((uintptr_t)(dstCursor + bytesLeft) & 0xFFFFFFF8u);
                    bytesLeft &= 7;
                    while (dstCursor != alignedEnd) {
                        __asm {
                            mov eax, srcCursor
                            mov edx, dstCursor
                            fld qword ptr [eax]
                            fstp qword ptr [edx]
                        }
                        srcCursor += 8;
                        dstCursor += 8;
                    }
                }
                if (bytesLeft >= 4) {
                    *(unsigned int *)dstCursor = *(unsigned int *)srcCursor;
                    dstCursor += 4;
                    srcCursor += 4;
                    bytesLeft -= 4;
                }
            }
            if (bytesLeft >= 2) {
                *(unsigned short *)dstCursor = *(unsigned short *)srcCursor;
                srcCursor += 2;
                dstCursor += 2;
                bytesLeft -= 2;
            }
        }
        if (bytesLeft >= 1) {
            *dstCursor = *srcCursor;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  BlitRow (0x52F592)                                                  */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_BlitRow_52F592(const void *srcPixels,
                                  struct insane_bitmap *srcFormat,
                                  int pixelCount, void *palette,
                                  void *dstPixels, struct insane_bitmap *dstFormat,
                                  void *convTable) {
    int nextCount;
    int firstCount;
    int dstIsNative;
    int srcIsNative;
    int bufIdx;
    int count;

    if (srcFormat->bitsPerPixel == dstFormat->bitsPerPixel
     && srcFormat->colorModel  == dstFormat->colorModel
     && ((srcFormat->colorModel != 1 && srcFormat->colorModel != 2)
         || (srcFormat->rShift == dstFormat->rShift
          && srcFormat->gShift == dstFormat->gShift
          && srcFormat->bShift == dstFormat->bShift))) {
        /* The original calls rogueMemory_Copy_4EA239 here (x87 block copy, which
         * quiets signaling-NaN pixel pairs). insane cannot call rogue, so
         * bitmap_CopyRowBytes is a port-only copy of it, not a memcpy. */
        bitmap_CopyRowBytes(dstPixels, srcPixels, dstFormat->bytesPerPixel * pixelCount);
        return 0;
    } else if (convTable && !srcFormat->colorModel && srcFormat->bytesPerPixel == 1) {
        bitmap_BlitPalette8_533CA4(dstPixels, (const unsigned char *)srcPixels,
                                   (unsigned int)pixelCount, dstFormat->bytesPerPixel,
                                   convTable);
        return 0;
    } else if (convTable && srcFormat->bytesPerPixel == 2 && dstFormat->colorModel) {
        bitmap_RemapIndices16_533D46(dstPixels, (const unsigned short *)srcPixels,
                                     (unsigned int)pixelCount, dstFormat->bytesPerPixel,
                                     convTable);
        return 0;
    } else {
        srcIsNative = srcFormat->colorModel == 2
           && srcFormat->bytesPerPixel == 4
           && !srcFormat->rShift
           && srcFormat->gShift == 8
           && srcFormat->bShift == 16;
        dstIsNative = dstFormat->colorModel == 2
           && dstFormat->bytesPerPixel == 4
           && !dstFormat->rShift
           && dstFormat->gShift == 8
           && dstFormat->bShift == 16;
        if (pixelCount >= 1280) firstCount = 1280;
        else                    firstCount = pixelCount;
        for (count = firstCount; count > 0; count = nextCount) {
            if (srcIsNative) {
                if (bitmap_ConvertFromARGB32_53000E(dstPixels, dstFormat,
                                                    (unsigned int)count, palette,
                                                    srcPixels)) {
                    return -1;
                }
            } else if (dstIsNative) {
                if (bitmap_ConvertToARGB32_52F874(srcPixels, srcFormat,
                                                  (unsigned int)count, palette,
                                                  (unsigned int *)dstPixels)) {
                    return -1;
                }
            } else {
                bufIdx = ++bitmap_TempBufferIndex_6BEE8C & 1;
                if (bitmap_ConvertToARGB32_52F874(srcPixels, srcFormat,
                                                  (unsigned int)count, palette,
                                                  &bitmap_TempBuffer_728D00[1280 * bufIdx])) {
                    return -1;
                }
                if (bitmap_ConvertFromARGB32_53000E(dstPixels, dstFormat,
                                                    (unsigned int)count, palette,
                                                    &bitmap_TempBuffer_728D00[1280 * bufIdx])) {
                    return -1;
                }
            }
            pixelCount -= count;
            srcPixels   = (const char *)srcPixels + srcFormat->bytesPerPixel * count;
            dstPixels   = (char *)dstPixels + dstFormat->bytesPerPixel * count;
            if (pixelCount >= 1280) nextCount = 1280;
            else                    nextCount = pixelCount;
        }
        return 0;
    }
}

/* ------------------------------------------------------------------ */
/*  AccumulateArea (0x5328EC)                                           */
/* ------------------------------------------------------------------ */

void __cdecl bitmap_AccumulateArea_5328EC(int *accumR, int *accumG, int *accumB,
                                          int *accumWeight, int *accumAlpha,
                                          const unsigned char *srcRow,
                                          const struct hal_color_rgba *palette,
                                          int xStart, int xEnd, int yWeight) {
    int                          x;
    int                          leftWeight;
    int                          rightWeight;
    const struct hal_color_rgba *leftColor;
    const struct hal_color_rgba *midColor;
    const struct hal_color_rgba *rightColor;
    unsigned char                leftIdx;
    unsigned char                midIdx;
    (void)accumAlpha;

    x = xStart & 0xFFFFF000;
    if (x < xStart) {
        leftIdx     = *srcRow++;
        leftColor   = &palette[leftIdx];
        leftWeight  = ((x - xStart + 4096) * yWeight) >> 12;
        *accumR    += leftWeight * leftColor->r;
        *accumG    += leftWeight * leftColor->g;
        *accumB    += leftWeight * leftColor->b;
        *accumWeight += leftWeight;
        x += 4096;
    }
    while (x <= xEnd - 4096) {
        midIdx    = *srcRow++;
        midColor  = &palette[midIdx];
        *accumR  += midColor->r << 12;
        *accumG  += midColor->g << 12;
        *accumB  += midColor->b << 12;
        *accumWeight += 4096;
        x += 4096;
    }
    if (x < xEnd) {
        rightColor   = &palette[*srcRow];
        rightWeight  = ((xEnd - x) * yWeight) >> 12;
        *accumR     += rightWeight * rightColor->r;
        *accumG     += rightWeight * rightColor->g;
        *accumB     += rightWeight * rightColor->b;
        *accumWeight += rightWeight;
    }
}

/* ------------------------------------------------------------------ */
/*  ScaleBlitPalette (0x532640)                                         */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_ScaleBlitPalette_532640(struct insane_bitmap *dstBitmap,
                                           struct insane_bitmap *srcBitmap,
                                           int dstX, int dstY,
                                           int dstWidth, int dstHeight,
                                           int srcX, int srcY,
                                           int srcWidth, int srcHeight,
                                           const struct hal_color_rgba *palette,
                                           int paletteOffset, int paletteSize) {
    int            result;
    char           nearest;
    int            accumR;
    int            accumB;
    int            accumWeight;
    int            accumG;
    int            accumAlpha;
    int            yPos;
    int            dstStride;
    unsigned char *dstCursor;
    char          *srcBase;
    int            rowsDone;
    int            colsDone;
    int            yStep;
    int            xStep;
    int            ySrcEnd;
    char          *srcRowBase;
    int            ySrcStart;
    unsigned char *srcRow;
    int            xEnd;
    int            xStart;
    int            srcStride;
    (void)srcStride;

    dstCursor = (unsigned char *)dstBitmap->pixels;
    srcBase    = (char *)srcBitmap->pixels;
    dstStride  = dstBitmap->width;
    srcStride    = srcBitmap->width;
    dstCursor += dstX + dstStride * dstY;
    srcBase    += srcX + srcBitmap->width * srcY;
    xStep = (srcWidth  << 12) / dstWidth;
    yStep = (srcHeight << 12) / dstHeight;
    ySrcStart = 0;
    result = yStep;
    ySrcEnd = yStep;
    rowsDone = 0;
    while (rowsDone < dstHeight) {
        srcRowBase    = &srcBase[srcBitmap->width * (ySrcStart >> 12)];
        xStart = 0;
        xEnd   = xStep;
        colsDone    = 0;
        while (colsDone < dstWidth) {
            srcRow      = (unsigned char *)&srcRowBase[xStart >> 12];
            accumR      = 0;
            accumG      = 0;
            accumB      = 0;
            accumWeight = 0;
            accumAlpha  = 0;
            yPos         = ySrcStart & 0xFFFFF000;
            if ((int)(ySrcStart & 0xFFFFF000) < ySrcStart) {
                bitmap_AccumulateArea_5328EC(&accumR, &accumG, &accumB, &accumWeight,
                                             &accumAlpha, srcRow,
                                             palette,
                                             xStart, xEnd, yPos - ySrcStart + 4096);
                srcRow += srcBitmap->width;
                yPos    += 4096;
            }
            while (yPos <= ySrcEnd - 4096) {
                bitmap_AccumulateArea_5328EC(&accumR, &accumG, &accumB, &accumWeight,
                                             &accumAlpha, srcRow,
                                             palette,
                                             xStart, xEnd, 4096);
                srcRow += srcBitmap->width;
                yPos    += 4096;
            }
            if (yPos < ySrcEnd) {
                bitmap_AccumulateArea_5328EC(&accumR, &accumG, &accumB, &accumWeight,
                                             &accumAlpha, srcRow,
                                             palette,
                                             xStart, xEnd, ySrcEnd - yPos);
                yPos += 4096;
            }
            if ((double)accumAlpha * 0.5 < (double)accumWeight && accumWeight) {
                nearest = (char)bitmap_FindNearestColor_50163C(
                        palette, paletteOffset, paletteSize,
                        accumR / accumWeight, accumG / accumWeight, accumB / accumWeight);
                *dstCursor++ = (unsigned char)(nearest + paletteOffset);
            } else {
                ++dstCursor;
            }
            ++colsDone;
            xStart = xEnd;
            xEnd  += xStep;
        }
        dstCursor += dstStride - dstWidth;
        ++rowsDone;
        ySrcStart    = ySrcEnd;
        result = yStep + ySrcEnd;
        ySrcEnd   += yStep;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  ScaleBlit (0x532AE0)                                                */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_ScaleBlit_532AE0(struct insane_bitmap *dstBitmap, struct rect_xywh *clipRect,
                                    int dstX, int dstY, int dstWidth, int dstHeight,
                                    struct insane_bitmap *srcBitmap,
                                    int srcX, int srcY, int srcWidth, int srcHeight) {
    int            v11;
    int            result;
    unsigned char *srcPixels;
    int            yErr;
    int            rowsLeft;

    srcPixels = (unsigned char *)(ptrdiff_t)(srcBitmap->bytesPerPixel * srcX
                                             + srcBitmap->stride * srcY
                                             + (int)(ptrdiff_t)srcBitmap->pixels);
    yErr     = -dstHeight;
    rowsLeft = dstHeight;
    result   = 0;
    while (1) {
        v11    = rowsLeft;
        result = --rowsLeft;
        if (!v11) break;
        bitmap_DrawLineTextured_5340D0(dstBitmap, clipRect, dstX, dstY, dstX + dstWidth - 1, dstY,
                                       srcWidth, srcPixels);
        yErr += srcHeight;
        while (yErr > 0) {
            yErr      -= dstHeight;
            srcPixels += srcBitmap->stride;
        }
        ++dstY;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  Blit (0x533267)                                                     */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_Blit_533267(struct insane_bitmap *dstBitmap,
                               struct rect_xywh *clipRect, int x, int y,
                               struct insane_bitmap *srcBitmap, int startIndex) {
    int                dstStride;
    int               *dstPixels;
    unsigned short    *srcPixels;
    int                i;
    int                srcStride;
    int                srcRow;
    int                srcCol;
    int                height;
    int                pixelCount;
    struct rect_xywh defaultRect;
    int                delta;
    int                result;
    (void)delta;

    if (!clipRect) {
        clipRect       = &defaultRect;
        defaultRect.x    = 0;
        defaultRect.y    = 0;
        defaultRect.width  = dstBitmap->width;
        defaultRect.height = dstBitmap->height;
    }
    srcCol        = 0;
    srcRow        = 0;
    pixelCount = srcBitmap->width;
    height     = srcBitmap->height;
    delta        = clipRect->x - x;
    if (delta > 0) {
        srcCol        = delta;
        pixelCount -= delta;
        x         += delta;
    }
    delta = clipRect->y - y;
    if (delta > 0) {
        srcRow     = delta;
        height -= delta;
        y     += delta;
    }
    if (pixelCount + x > clipRect->width + clipRect->x) {
        pixelCount = clipRect->width + clipRect->x - x;
    }
    result = height + y;
    if (height + y > clipRect->height + clipRect->y) {
        result = clipRect->height + clipRect->y - y;
        height = result;
    }
    if (pixelCount > 0 && height > 0) {
        dstStride    = dstBitmap->stride;
        srcStride       = srcBitmap->stride;
        dstPixels = (int *)((char *)dstBitmap->pixels + y * dstStride + dstBitmap->bytesPerPixel * x);
        result    = srcBitmap->bytesPerPixel * srcCol;
        srcPixels = (unsigned short *)((char *)srcBitmap->pixels + (srcRow + height - 1) * srcStride + result);
        for (i = height; i > 0; --i) {
            /* Quirk: the integer startIndex goes into BlitRow's palette slot
             * (0x5333FA pushes it as the 4th argument). */
            bitmap_BlitRow_52F592(srcPixels, srcBitmap, pixelCount,
                                  (void *)(intptr_t)startIndex, dstPixels, dstBitmap, 0);
            result = (int)(ptrdiff_t)dstPixels + dstStride;
            dstPixels = (int *)((char *)dstPixels + dstStride);
            srcPixels = (unsigned short *)((char *)srcPixels - srcStride);
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  BlitMasked (0x533420)                                               */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_BlitMasked_533420(struct insane_bitmap *dstBitmap,
                                     struct rect_xywh *clipRect, int x, int y,
                                     struct insane_bitmap *srcBitmap, void *palette,
                                     unsigned short alpha, unsigned int stencilColor) {
    int                result;
    int                dstIndexed8;
    int                srcIndexed8;
    unsigned short    *dstPixels;
    unsigned char     *srcPixels;
    int                srcRow;
    int                srcCol;
    int                height;
    int                width;
    struct rect_xywh defaultRect;
    int                delta;

    result = alpha;
    if (alpha) {
        if (++bitmap_MaskedDepth_6C5298 < 2) {
            if (!clipRect) {
                clipRect            = &defaultRect;
                defaultRect.x       = 0;
                defaultRect.y       = 0;
                defaultRect.width   = dstBitmap->width;
                defaultRect.height  = dstBitmap->height;
            }
            srcCol = 0;
            srcRow = 0;
            width  = srcBitmap->width;
            height = srcBitmap->height;
            delta  = clipRect->x - x;
            if (delta > 0) {
                srcCol = delta;
                width -= delta;
                x     += delta;
            }
            delta = clipRect->y - y;
            if (delta > 0) {
                srcRow  = delta;
                height -= delta;
                y      += delta;
            }
            if (width + x > clipRect->width + clipRect->x) {
                width = clipRect->width + clipRect->x - x;
            }
            if (height + y > clipRect->height + clipRect->y) {
                height = clipRect->height + clipRect->y - y;
            }
            if (width > 0 && height > 0) {
                srcIndexed8 = !srcBitmap->colorModel && srcBitmap->bytesPerPixel == 1;
                dstIndexed8 = !dstBitmap->colorModel && dstBitmap->bytesPerPixel == 1;
                dstPixels = (unsigned short *)((char *)dstBitmap->pixels + y * dstBitmap->stride
                                               + dstBitmap->bytesPerPixel * x);
                srcPixels = (unsigned char *)srcBitmap->pixels + srcRow * srcBitmap->stride
                                      + srcBitmap->bytesPerPixel * srcCol;
                if (srcIndexed8 && dstIndexed8) {
                    if (srcBitmap->rSlot.palette) {
                        bitmap_BlitMasked8to8_533A3A((unsigned char *)dstPixels, dstBitmap,
                                          srcPixels, srcBitmap,
                                          srcBitmap->rSlot.palette,
                                          width, height, alpha, (char)stencilColor);
                    } else {
                        bitmap_BlitMasked8to8_533A3A((unsigned char *)dstPixels, dstBitmap,
                                          srcPixels, srcBitmap, (const struct hal_color_rgba *)palette,
                                          width, height, alpha, (char)stencilColor);
                    }
                } else if (srcIndexed8) {
                    if (srcBitmap->rSlot.palette) {
                        bitmap_BlitMasked8to16_533A05(dstPixels, dstBitmap,
                                          (unsigned short *)srcPixels, srcBitmap,
                                          srcBitmap->rSlot.palette,
                                          (unsigned int)width, height,
                                          alpha, stencilColor, (unsigned int)bitmap_MaskedDepth_6C5298);
                    } else {
                        bitmap_BlitMasked8to16_533A05(dstPixels, dstBitmap,
                                          (unsigned short *)srcPixels, srcBitmap, palette,
                                          (unsigned int)width, height,
                                          alpha, stencilColor, (unsigned int)bitmap_MaskedDepth_6C5298);
                    }
                } else if (srcBitmap->rSlot.palette) {
                    bitmap_BlitMasked16to16_53370D(dstPixels, dstBitmap,
                                      (unsigned short *)srcPixels, srcBitmap,
                                      srcBitmap->rSlot.palette,
                                      (unsigned int)width, height,
                                      alpha, stencilColor, (unsigned int)bitmap_MaskedDepth_6C5298);
                } else {
                    bitmap_BlitMasked16to16_53370D(dstPixels, dstBitmap,
                                      (unsigned short *)srcPixels, srcBitmap, palette,
                                      (unsigned int)width, height,
                                      alpha, stencilColor, (unsigned int)bitmap_MaskedDepth_6C5298);
                }
            }
        }
        return --bitmap_MaskedDepth_6C5298;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  sub_53370D (scanline worker for BlitMasked, 16bpp path)             */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_BlitMasked16to16_53370D(unsigned short *dstPixels,
                              struct insane_bitmap *dstFormat,
                              unsigned short *srcPixels,
                              struct insane_bitmap *srcFormat,
                              void *palette, unsigned int width,
                              int height, int alpha, unsigned int stencilColor, int depth) {
    int            v11;
    int            result;
    int            dstIsNative;
    int            srcIsNative;
    unsigned char *alphaTab;
    unsigned char *invAlphaTab;
    unsigned char *alphaRow;
    unsigned int   pixelsLeft;
    unsigned int  *dstCursor;
    unsigned int  *srcCursor;
    int            blendAlpha;
    unsigned int  *srcARGBBuf    = NULL;
    unsigned int  *dstARGBBuf = NULL;
    unsigned int   ebx;

    BM_BYTE3(stencilColor) = 0xFFu;
    srcIsNative = srcFormat->colorModel == 2
       && srcFormat->bytesPerPixel == 4
       && !srcFormat->rShift
       && srcFormat->gShift == 8
       && srcFormat->bShift == 16;
    dstIsNative = dstFormat->colorModel == 2
       && dstFormat->bytesPerPixel == 4
       && !dstFormat->rShift
       && dstFormat->gShift == 8
       && dstFormat->bShift == 16;
    if (!srcIsNative) srcARGBBuf    = &bitmap_TempARGB_6BEE98[2 * depth + 1280];
    if (!dstIsNative) dstARGBBuf = (unsigned int *)((char *)&bitmap_MaskedScratch_6C2A98 + 8 * depth);
    result = 0;
    while (1) {
        v11    = height;
        result = --height;
        if (!v11) break;
        alphaRow = bitmap_AlphaLUT_5C27F0[alpha];
        if (srcIsNative) {
            srcARGBBuf = (unsigned int *)srcPixels;
        } else {
            result = bitmap_ConvertToARGB32_52F874(srcPixels, srcFormat,
                                                     width, palette, srcARGBBuf);
            if (result) return result;
        }
        if (dstIsNative) {
            dstARGBBuf = (unsigned int *)dstPixels;
        } else {
            result = bitmap_ConvertToARGB32_52F874(dstPixels, dstFormat,
                                                     width, palette, dstARGBBuf);
            if (result) return result;
        }
        srcCursor = srcARGBBuf;
        dstCursor = dstARGBBuf;
        pixelsLeft = width;
        while (pixelsLeft--) {
            if (*((unsigned char *)srcCursor + 3)) {
                blendAlpha = alphaRow[*((unsigned char *)srcCursor + 3)];
                if ((unsigned int)blendAlpha < 0xF0) {
                    if (alphaRow[*((unsigned char *)srcCursor + 3)] > 0x10u) {
                        alphaTab = bitmap_AlphaLUT_5C27F0[blendAlpha];
                        invAlphaTab = bitmap_AlphaLUT_5C27F0[255 - blendAlpha];
                        if (*((unsigned char *)dstCursor + 3) > blendAlpha) {
                            BM_LOBYTE(blendAlpha) = *((unsigned char *)dstCursor + 3);
                        }
                        ebx = *((unsigned char *)dstCursor + 2);
                        *dstCursor = ((unsigned int)(unsigned char)blendAlpha << 24)
                             | ((unsigned int)(unsigned char)(invAlphaTab[ebx] + alphaTab[BM_BYTE2(stencilColor)]) << 16)
                             | ((unsigned int)(unsigned char)(invAlphaTab[*((unsigned char *)dstCursor + 1)]
                                                              + alphaTab[BM_BYTE1(stencilColor)]) << 8)
                             | (unsigned int)(unsigned char)(invAlphaTab[*(unsigned char *)dstCursor]
                                                             + alphaTab[(unsigned char)stencilColor]);
                    }
                } else {
                    *dstCursor = stencilColor;
                }
            }
            ++srcCursor;
            ++dstCursor;
        }
        if (!dstIsNative) {
            result = bitmap_ConvertFromARGB32_53000E((int *)dstPixels, dstFormat,
                                                     width, palette,
                                                     (unsigned short *)dstARGBBuf);
            if (result) break;
        }
        dstPixels  = (unsigned short *)((char *)dstPixels + dstFormat->stride);
        srcPixels = (unsigned short *)((char *)srcPixels + srcFormat->stride);
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  sub_533A05 -- wrapper.                                              */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_BlitMasked8to16_533A05(unsigned short *dstPixels,
                                          struct insane_bitmap *dstFormat,
                                          unsigned short *srcPixels,
                                          struct insane_bitmap *srcFormat, void *palette,
                                          unsigned int width, int height, int alpha,
                                          unsigned int stencilColor, int depth) {
    return bitmap_BlitMasked16to16_53370D(dstPixels, dstFormat, srcPixels, srcFormat, palette,
                                          width, height, alpha, stencilColor, depth);
}

/* ------------------------------------------------------------------ */
/*  sub_533A3A (scanline worker for BlitMasked, 8bpp palette mask)     */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_BlitMasked8to8_533A3A(unsigned char *dstPixels, struct insane_bitmap *dstBitmap,
                                         const unsigned char *srcPixels,
                                         struct insane_bitmap *srcBitmap,
                                         const struct hal_color_rgba *palette, int width, int height,
                                         int alpha, char stencilColor) {
    int            result;
    int            rowsLeft;
    int            colsLeft;
    unsigned char *dstCursor;
    const unsigned char *srcCursor;
    (void)alpha;

    result   = height;
    rowsLeft = height;
    while (rowsLeft--) {
        dstCursor = dstPixels;
        srcCursor = srcPixels;
        colsLeft  = width;
        while (colsLeft--) {
            if (((const unsigned char *)palette)[4 * *srcCursor++ + 3] & 0x80) {
                *dstCursor = (unsigned char)stencilColor;
            }
            ++dstCursor;
        }
        dstPixels += dstBitmap->stride;
        result     = (int)(ptrdiff_t)dstPixels;
        srcPixels += srcBitmap->stride;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  BlitPalette8 (0x533CA4)                                             */
/* ------------------------------------------------------------------ */

void __cdecl bitmap_BlitPalette8_533CA4(void *dst, const unsigned char *srcIndices,
                                        unsigned int pixelCount, int dstBpp,
                                        void *convTable) {
    unsigned char       *dstPtr;
    const unsigned char *srcPtr;
    int                  count;
    int                  pairValue;
    int                  v9;
    unsigned char        v10;
    int                  v11;
    int                  v12;
    int                  pairCount;
    int                  v14;
    int                  v15;

    dstPtr = dst;
    srcPtr = srcIndices;
    count = (int)pixelCount;
    pairValue = 0;
    BM_HIWORD(pairValue) = BM_HIWORD(dstBpp);
    switch ((unsigned char)dstBpp) {
    case 1:
        v9 = 0;
        do {
            BM_LOBYTE(v9) = *srcPtr++;
            *dstPtr = *((unsigned char *)convTable + v9);
            v10 = (count-- <= 1);
            ++dstPtr;
        } while (!v10);
        break;
    case 2:
        v11 = 0;
        v12 = 0;
        BM_HIWORD(v12) = 0;
        pairCount = (int)(pixelCount >> 1);
        if (pixelCount & 1) {
            BM_LOBYTE(v11) = *srcIndices;
            srcPtr = srcIndices + 1;
            *(unsigned short *)dst = *((unsigned short *)convTable + v11);
            dstPtr = (unsigned char *)dst + 2;
        }
        do {
            BM_LOWORD(v12) = *(unsigned short *)srcPtr;
            BM_LOBYTE(v11) = BM_HIBYTE_R(*(unsigned short *)srcPtr);
            BM_LOWORD(pairValue)  = *((unsigned short *)convTable + v11);
            BM_BYTE1(v12)  = 0;
            pairValue <<= 16;
            BM_LOWORD(pairValue)  = *((unsigned short *)convTable + v12);
            srcPtr += 2;
            *(unsigned int *)dstPtr = (unsigned int)pairValue;
            v10 = (pairCount-- <= 1);
            dstPtr += 4;
        } while (!v10);
        break;
    case 3:
        v14 = 0;
        do {
            BM_LOBYTE(v14) = *srcPtr;
            v14 *= 3;
            ++srcPtr;
            *(unsigned int *)dstPtr = *(unsigned int *)((char *)convTable + v14);
            v10 = (count-- <= 1);
            dstPtr += 3;
        } while (!v10);
        break;
    case 4:
        v15 = 0;
        do {
            BM_LOBYTE(v15) = *srcPtr++;
            *(unsigned int *)dstPtr = *((unsigned int *)convTable + v15);
            v10 = (count-- <= 1);
            dstPtr += 4;
        } while (!v10);
        break;
    }
}

/* ------------------------------------------------------------------ */
/*  sub_5340D0 (0x5340D0) -- Bresenham line-pattern rasterizer,         */
/*                           8 octants x 4 bpp. Clips to @c a2 if       */
/*                           non-NULL, else to @c a1 bounds.            */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_DrawLineTextured_5340D0(struct insane_bitmap *dstBitmap, struct rect_xywh *clipRect,
                                          int x1, int y1, int x2, int y2, int srcLength,
                                          unsigned char *srcPixels) {
    int             result;
    int             v9, v10, v11, v12, v13, v14, v15, v16, v17, v18, v19, v20;
    int             v21, v22, v23, v24, v25, v26, v27, v28, v29, v30, v31, v32;
    int             v33, v34, v35, v36, v37, v38;
    int             bytesPerPixel;
    unsigned int   *dstCursor4;
    int             tex4_D, tex4_U, tex4_R, tex4_L, tex4_DRx, tex4_DRy, tex4_DLx, tex4_DLy, tex4_URx, tex4_URy, tex4_ULx, tex4_ULy;
    int             err4_DRx, err4_DRy, err4_DLx, err4_DLy, err4_URx, err4_URy, err4_ULx, err4_ULy;
    int             cnt4_D, cnt4_U, cnt4_R, cnt4_L, cnt4_DRx, cnt4_DRy, cnt4_DLx, cnt4_DLy, cnt4_URx, cnt4_URy, cnt4_ULx, cnt4_ULy;
    int             stride4;
    unsigned char  *dstCursor3;
    int             tex3_D, tex3_U, tex3_R, tex3_L, tex3_DRx, tex3_DRy, tex3_DLx, tex3_DLy, tex3_URx, tex3_URy, tex3_ULx, tex3_ULy;
    int             err3_DRx, err3_DRy, err3_DLx, err3_DLy, err3_URx, err3_URy, err3_ULx, err3_ULy;
    int             cnt3_D, cnt3_U, cnt3_R, cnt3_L, cnt3_DRx, cnt3_DRy, cnt3_DLx, cnt3_DLy, cnt3_URx, cnt3_URy, cnt3_ULx, cnt3_ULy;
    int             stride3;
    unsigned short *dstCursor2;
    int             tex2_D, tex2_U, tex2_R, tex2_L, tex2_DRx, tex2_DRy, tex2_DLx, tex2_DLy, tex2_URx, tex2_URy, tex2_ULx, tex2_ULy;
    int             err2_DRx, err2_DRy, err2_DLx, err2_DLy, err2_URx, err2_URy, err2_ULx, err2_ULy;
    int             cnt2_D, cnt2_U, cnt2_R, cnt2_L, cnt2_DRx, cnt2_DRy, cnt2_DLx, cnt2_DLy, cnt2_URx, cnt2_URy, cnt2_ULx, cnt2_ULy;
    int             stride2;
    unsigned char  *dstCursor1;
    int             tex1_D, tex1_U, tex1_R, tex1_L, tex1_DRx, tex1_DRy, tex1_DLx, tex1_DLy, tex1_URx, tex1_URy, tex1_ULx, tex1_ULy;
    int             err1_DRx, err1_DRy, err1_DLx, err1_DLy, err1_URx, err1_URy, err1_ULx, err1_ULy;
    int             cnt1_D, cnt1_U, cnt1_R, cnt1_L, cnt1_DRx, cnt1_DRy, cnt1_DLx, cnt1_DLy, cnt1_URx, cnt1_URy, cnt1_ULx, cnt1_ULy;
    int             stride1;
    int             clipBottom;
    int             clipTop;
    int             clipRight;
    int             clipLeft;
    int             dx1, v181, stepsL1, dx2, v184, stepsL2, dx3, v187, stepsL3, dx4, v190, stepsL4;
    int             dy1, v193, stepsU1, dy2, v196, stepsU2, dy3, v199, stepsU3, dy4, v202, stepsU4;

    if (clipRect) {
        clipLeft = clipRect->x;
        clipTop = clipRect->y;
        clipRight = clipRect->x + clipRect->width - 1;
        clipBottom = clipTop + clipRect->height - 1;
    } else {
        clipLeft = 0;
        clipTop = 0;
        clipRight = dstBitmap->width - 1;
        clipBottom = dstBitmap->height - 1;
    }
    result = x2;
    if (x2 != x1) {
        if (x1 >= clipLeft) {
            if (x1 > clipRight) {
                if (x2 > clipRight) return result;
                y1     = (clipRight - x2) * (y1 - y2) / (x1 - x2) + y2;
                result = clipRight;
                x1     = clipRight;
            }
        } else {
            if (x2 < clipLeft) return result;
            y1     = (clipLeft - x2) * (y1 - y2) / (x1 - x2) + y2;
            result = clipLeft;
            x1     = clipLeft;
        }
    }
    if (x2 == x1) {
        if (x2 < clipLeft || x2 > clipRight) return result;
    } else if (x2 >= clipLeft) {
        if (x2 > clipRight) {
            y2 = (clipRight - x1) * (y2 - y1) / (x2 - x1) + y1;
            x2 = clipRight;
        }
    } else {
        y2 = (clipLeft - x1) * (y2 - y1) / (x2 - x1) + y1;
        x2 = clipLeft;
    }
    result = y2;
    if (y2 != y1) {
        if (y1 >= clipTop) {
            if (y1 > clipBottom) {
                if (y2 > clipBottom) return result;
                x1     = (clipBottom - y2) * (x1 - x2) / (y1 - y2) + x2;
                result = clipBottom;
                y1     = clipBottom;
            }
        } else {
            if (y2 < clipTop) return result;
            x1     = (clipTop - y2) * (x1 - x2) / (y1 - y2) + x2;
            result = clipTop;
            y1     = clipTop;
        }
    }
    if (y2 == y1) {
        if (y2 < clipTop || y2 > clipBottom) return result;
    } else if (y2 >= clipTop) {
        if (y2 > clipBottom) {
            x2 = (clipBottom - y1) * (x2 - x1) / (y2 - y1) + x1;
            y2 = clipBottom;
        }
    } else {
        x2 = (clipTop - y1) * (x2 - x1) / (y2 - y1) + x1;
        y2 = clipTop;
    }
    bytesPerPixel    = dstBitmap->bytesPerPixel;
    result = bytesPerPixel - 1;
    switch (bytesPerPixel) {
    case 1:
        stride1 = dstBitmap->stride;
        dstCursor1 = (unsigned char *)(ptrdiff_t)(y1 * stride1 + x1 + (int)(ptrdiff_t)dstBitmap->pixels);
        dx1 = x2 - x1;
        dy1 = y2 - y1;
        if (dx1) {
            if (dy1) {
                if (dx1 < 0 || dy1 < 0) {
                    if (dy1 < 0) {
                        if (dx1 < 0) {
                            if (-dx1 <= -dy1) {
                                cnt1_ULy = 1 - dy1;
                                err1_ULy = -dy1 >> 1;
                                tex1_ULy = -dy1;
                                while (1) {
                                    v18    = cnt1_ULy;
                                    result = --cnt1_ULy;
                                    if (v18 <= 0) break;
                                    *dstCursor1 = *srcPixels;
                                    dstCursor1 -= stride1;
                                    err1_ULy += dx1;
                                    if (err1_ULy < 0) { err1_ULy -= dy1; --dstCursor1; }
                                    tex1_ULy -= srcLength;
                                    while (tex1_ULy < 0) { tex1_ULy = tex1_ULy - dy1 + 1; ++srcPixels; }
                                }
                            } else {
                                cnt1_ULx = 1 - dx1;
                                err1_ULx = -dx1 >> 1;
                                result = -dx1;
                                tex1_ULx = -dx1;
                                while (1) {
                                    v17 = cnt1_ULx--;
                                    if (v17 <= 0) break;
                                    *dstCursor1-- = *srcPixels;
                                    err1_ULx += dy1;
                                    if (err1_ULx < 0) { err1_ULx -= dx1; dstCursor1 -= stride1; }
                                    result = tex1_ULx - srcLength;
                                    tex1_ULx -= srcLength;
                                    while (tex1_ULx < 0) { result = tex1_ULx - dx1 + 1; tex1_ULx = result; ++srcPixels; }
                                }
                            }
                        } else if (dx1 <= -dy1) {
                            cnt1_URy = 1 - dy1;
                            err1_URy = -dy1 >> 1;
                            tex1_URy = -dy1;
                            while (1) {
                                v16    = cnt1_URy;
                                result = --cnt1_URy;
                                if (v16 <= 0) break;
                                *dstCursor1 = *srcPixels;
                                dstCursor1 -= stride1;
                                err1_URy -= dx1;
                                if (err1_URy < 0) { err1_URy -= dy1; ++dstCursor1; }
                                tex1_URy -= srcLength;
                                while (tex1_URy < 0) { tex1_URy = tex1_URy - dy1 + 1; ++srcPixels; }
                            }
                        } else {
                            cnt1_URx = dx1 + 1;
                            err1_URx = dx1 >> 1;
                            tex1_URx = dx1;
                            while (1) {
                                v15    = cnt1_URx;
                                result = --cnt1_URx;
                                if (v15 <= 0) break;
                                *dstCursor1++ = *srcPixels;
                                err1_URx += dy1;
                                if (err1_URx < 0) { err1_URx += dx1; dstCursor1 -= stride1; }
                                tex1_URx -= srcLength;
                                while (tex1_URx < 0) { tex1_URx += dx1 + 1; ++srcPixels; }
                            }
                        }
                    } else if (-dx1 <= dy1) {
                        cnt1_DLy = dy1 + 1;
                        err1_DLy = dy1 >> 1;
                        result = dy1;
                        tex1_DLy = dy1;
                        while (1) {
                            v14 = cnt1_DLy--;
                            if (v14 <= 0) break;
                            *dstCursor1  = *srcPixels;
                            result = (int)(ptrdiff_t)&dstCursor1[stride1];
                            dstCursor1  += stride1;
                            err1_DLy  += dx1;
                            if (err1_DLy < 0) {
                                result = dy1 + err1_DLy;
                                err1_DLy  += dy1;
                                --dstCursor1;
                            }
                            tex1_DLy -= srcLength;
                            while (tex1_DLy < 0) { tex1_DLy += dy1 + 1; result = (int)(ptrdiff_t)++srcPixels; }
                        }
                    } else {
                        cnt1_DLx = 1 - dx1;
                        err1_DLx = -dx1 >> 1;
                        result = -dx1;
                        tex1_DLx = -dx1;
                        while (1) {
                            v13 = cnt1_DLx--;
                            if (v13 <= 0) break;
                            *dstCursor1  = *srcPixels;
                            result = (int)(ptrdiff_t)--dstCursor1;
                            err1_DLx -= dy1;
                            if (err1_DLx < 0) {
                                result = err1_DLx - dx1;
                                err1_DLx  -= dx1;
                                dstCursor1  += stride1;
                            }
                            tex1_DLx -= srcLength;
                            while (tex1_DLx < 0) { tex1_DLx = tex1_DLx - dx1 + 1; result = (int)(ptrdiff_t)++srcPixels; }
                        }
                    }
                } else if (dx1 <= dy1) {
                    cnt1_DRy = dy1 + 1;
                    err1_DRy = dy1 >> 1;
                    result = dy1;
                    tex1_DRy = dy1;
                    while (1) {
                        v12 = cnt1_DRy--;
                        if (v12 <= 0) break;
                        *dstCursor1  = *srcPixels;
                        result = (int)(ptrdiff_t)&dstCursor1[stride1];
                        dstCursor1  += stride1;
                        err1_DRy  -= dx1;
                        if (err1_DRy < 0) { err1_DRy += dy1; result = (int)(ptrdiff_t)++dstCursor1; }
                        tex1_DRy -= srcLength;
                        while (tex1_DRy < 0) { result = tex1_DRy; tex1_DRy += dy1 + 1; ++srcPixels; }
                    }
                } else {
                    cnt1_DRx = dx1 + 1;
                    err1_DRx = dx1 >> 1;
                    tex1_DRx = dx1;
                    while (1) {
                        v11    = cnt1_DRx;
                        result = --cnt1_DRx;
                        if (v11 <= 0) break;
                        *dstCursor1++ = *srcPixels;
                        err1_DRx -= dy1;
                        if (err1_DRx < 0) { err1_DRx += dx1; dstCursor1 += stride1; }
                        tex1_DRx -= srcLength;
                        while (tex1_DRx < 0) { tex1_DRx += dx1 + 1; ++srcPixels; }
                    }
                }
            } else if (dx1 < 0) {
                stepsL1 = dx1 - 1;
                cnt1_L = -stepsL1;
                tex1_L = -stepsL1;
                while (1) {
                    result = cnt1_L--;
                    if (result <= 0) break;
                    *dstCursor1-- = *srcPixels;
                    tex1_L -= srcLength;
                    while (tex1_L < 0) { tex1_L -= stepsL1; ++srcPixels; }
                }
            } else {
                v181 = dx1 + 1;
                cnt1_R = v181;
                tex1_R = v181;
                while (1) {
                    result = cnt1_R--;
                    if (result <= 0) break;
                    *dstCursor1++ = *srcPixels;
                    tex1_R -= srcLength;
                    while (tex1_R < 0) { tex1_R += v181; ++srcPixels; }
                }
            }
        } else if (dy1) {
            if (dy1 <= 0) {
                stepsU1 = dy1 - 1;
                cnt1_U = -stepsU1;
                tex1_U = -stepsU1;
                while (1) {
                    v10    = cnt1_U;
                    result = --cnt1_U;
                    if (v10 <= 0) break;
                    *dstCursor1 = *srcPixels;
                    dstCursor1 -= stride1;
                    tex1_U -= srcLength;
                    while (tex1_U < 0) { tex1_U -= stepsU1; ++srcPixels; }
                }
            } else {
                v193 = dy1 + 1;
                cnt1_D = v193;
                tex1_D = v193;
                while (1) {
                    v9     = cnt1_D;
                    result = --cnt1_D;
                    if (v9 <= 0) break;
                    *dstCursor1 = *srcPixels;
                    dstCursor1 += stride1;
                    tex1_D -= srcLength;
                    while (tex1_D < 0) { tex1_D += v193; ++srcPixels; }
                }
            }
        } else {
            result = (int)(ptrdiff_t)srcPixels;
            *dstCursor1  = *srcPixels;
        }
        break;
    case 2:
        stride2 = dstBitmap->stride;
        dstCursor2 = (unsigned short *)(ptrdiff_t)(y1 * stride2 + (int)(ptrdiff_t)dstBitmap->pixels + 2 * x1);
        dx2 = x2 - x1;
        dy2 = y2 - y1;
        if (dx2) {
            if (dy2) {
                if (dx2 < 0 || dy2 < 0) {
                    if (dy2 < 0) {
                        if (dx2 < 0) {
                            if (-dx2 <= -dy2) {
                                cnt2_ULy = 1 - dy2;
                                err2_ULy = -dy2 >> 1;
                                tex2_ULy = -dy2;
                                while (1) {
                                    result = cnt2_ULy--;
                                    if (result <= 0) break;
                                    *dstCursor2 = *(unsigned short *)srcPixels;
                                    dstCursor2  = (unsigned short *)((char *)dstCursor2 - stride2);
                                    err2_ULy += dx2;
                                    if (err2_ULy < 0) { err2_ULy -= dy2; --dstCursor2; }
                                    tex2_ULy -= srcLength;
                                    while (tex2_ULy < 0) { tex2_ULy = tex2_ULy - dy2 + 1; srcPixels += 2; }
                                }
                            } else {
                                cnt2_ULx = 1 - dx2;
                                err2_ULx = -dx2 >> 1;
                                tex2_ULx = -dx2;
                                while (1) {
                                    v24    = cnt2_ULx;
                                    result = --cnt2_ULx;
                                    if (v24 <= 0) break;
                                    *dstCursor2-- = *(unsigned short *)srcPixels;
                                    err2_ULx += dy2;
                                    if (err2_ULx < 0) { err2_ULx -= dx2; dstCursor2 = (unsigned short *)((char *)dstCursor2 - stride2); }
                                    tex2_ULx -= srcLength;
                                    while (tex2_ULx < 0) { tex2_ULx = tex2_ULx - dx2 + 1; srcPixels += 2; }
                                }
                            }
                        } else if (dx2 <= -dy2) {
                            cnt2_URy = 1 - dy2;
                            err2_URy = -dy2 >> 1;
                            tex2_URy = -dy2;
                            while (1) {
                                result = cnt2_URy--;
                                if (result <= 0) break;
                                *dstCursor2 = *(unsigned short *)srcPixels;
                                dstCursor2  = (unsigned short *)((char *)dstCursor2 - stride2);
                                err2_URy -= dx2;
                                if (err2_URy < 0) { err2_URy -= dy2; ++dstCursor2; }
                                tex2_URy -= srcLength;
                                while (tex2_URy < 0) { tex2_URy = tex2_URy - dy2 + 1; srcPixels += 2; }
                            }
                        } else {
                            cnt2_URx = dx2 + 1;
                            err2_URx = dx2 >> 1;
                            tex2_URx = dx2;
                            while (1) {
                                result = cnt2_URx--;
                                if (result <= 0) break;
                                *dstCursor2++ = *(unsigned short *)srcPixels;
                                err2_URx += dy2;
                                if (err2_URx < 0) { err2_URx += dx2; dstCursor2 = (unsigned short *)((char *)dstCursor2 - stride2); }
                                tex2_URx -= srcLength;
                                while (tex2_URx < 0) { tex2_URx += dx2 + 1; srcPixels += 2; }
                            }
                        }
                    } else if (-dx2 <= dy2) {
                        cnt2_DLy = dy2 + 1;
                        err2_DLy = dy2 >> 1;
                        tex2_DLy = dy2;
                        while (1) {
                            v23    = cnt2_DLy;
                            result = --cnt2_DLy;
                            if (v23 <= 0) break;
                            *dstCursor2 = *(unsigned short *)srcPixels;
                            dstCursor2  = (unsigned short *)((char *)dstCursor2 + stride2);
                            err2_DLy += dx2;
                            if (err2_DLy < 0) { err2_DLy += dy2; --dstCursor2; }
                            tex2_DLy -= srcLength;
                            while (tex2_DLy < 0) { tex2_DLy += dy2 + 1; srcPixels += 2; }
                        }
                    } else {
                        cnt2_DLx = 1 - dx2;
                        err2_DLx = -dx2 >> 1;
                        tex2_DLx = -dx2;
                        while (1) {
                            v22    = cnt2_DLx;
                            result = --cnt2_DLx;
                            if (v22 <= 0) break;
                            *dstCursor2-- = *(unsigned short *)srcPixels;
                            err2_DLx -= dy2;
                            if (err2_DLx < 0) { err2_DLx -= dx2; dstCursor2 = (unsigned short *)((char *)dstCursor2 + stride2); }
                            tex2_DLx -= srcLength;
                            while (tex2_DLx < 0) { tex2_DLx = tex2_DLx - dx2 + 1; srcPixels += 2; }
                        }
                    }
                } else if (dx2 <= dy2) {
                    cnt2_DRy = dy2 + 1;
                    err2_DRy = dy2 >> 1;
                    tex2_DRy = dy2;
                    while (1) {
                        v21    = cnt2_DRy;
                        result = --cnt2_DRy;
                        if (v21 <= 0) break;
                        *dstCursor2 = *(unsigned short *)srcPixels;
                        dstCursor2  = (unsigned short *)((char *)dstCursor2 + stride2);
                        err2_DRy -= dx2;
                        if (err2_DRy < 0) { err2_DRy += dy2; ++dstCursor2; }
                        tex2_DRy -= srcLength;
                        while (tex2_DRy < 0) { tex2_DRy += dy2 + 1; srcPixels += 2; }
                    }
                } else {
                    cnt2_DRx = dx2 + 1;
                    err2_DRx = dx2 >> 1;
                    tex2_DRx = dx2;
                    while (1) {
                        result = cnt2_DRx--;
                        if (result <= 0) break;
                        *dstCursor2++ = *(unsigned short *)srcPixels;
                        err2_DRx -= dy2;
                        if (err2_DRx < 0) { err2_DRx += dx2; dstCursor2 = (unsigned short *)((char *)dstCursor2 + stride2); }
                        tex2_DRx -= srcLength;
                        while (tex2_DRx < 0) { tex2_DRx += dx2 + 1; srcPixels += 2; }
                    }
                }
            } else if (dx2 < 0) {
                stepsL2 = dx2 - 1;
                cnt2_L = -stepsL2;
                result = -stepsL2;
                tex2_L = -stepsL2;
                while (1) {
                    v20 = cnt2_L--;
                    if (v20 <= 0) break;
                    *dstCursor2  = *(unsigned short *)srcPixels;
                    result = (int)(ptrdiff_t)--dstCursor2;
                    tex2_L -= srcLength;
                    while (tex2_L < 0) { result = tex2_L - stepsL2; tex2_L -= stepsL2; srcPixels += 2; }
                }
            } else {
                v184 = dx2 + 1;
                cnt2_R = v184;
                result = v184;
                tex2_R = v184;
                while (1) {
                    v19 = cnt2_R--;
                    if (v19 <= 0) break;
                    *dstCursor2  = *(unsigned short *)srcPixels;
                    result = (int)(ptrdiff_t)++dstCursor2;
                    tex2_R -= srcLength;
                    while (tex2_R < 0) { tex2_R += v184; result = (int)(ptrdiff_t)(srcPixels + 2); srcPixels += 2; }
                }
            }
        } else if (dy2) {
            if (dy2 <= 0) {
                stepsU2 = dy2 - 1;
                cnt2_U = -stepsU2;
                tex2_U = -stepsU2;
                while (1) {
                    result = cnt2_U--;
                    if (result <= 0) break;
                    *dstCursor2 = *(unsigned short *)srcPixels;
                    dstCursor2  = (unsigned short *)((char *)dstCursor2 - stride2);
                    tex2_U -= srcLength;
                    while (tex2_U < 0) { tex2_U -= stepsU2; srcPixels += 2; }
                }
            } else {
                v196 = dy2 + 1;
                cnt2_D = v196;
                tex2_D = v196;
                while (1) {
                    result = cnt2_D--;
                    if (result <= 0) break;
                    *dstCursor2 = *(unsigned short *)srcPixels;
                    dstCursor2  = (unsigned short *)((char *)dstCursor2 + stride2);
                    tex2_D -= srcLength;
                    while (tex2_D < 0) { tex2_D += v196; srcPixels += 2; }
                }
            }
        } else {
            result = y1 * stride2 + (int)(ptrdiff_t)dstBitmap->pixels + 2 * x1;
            *dstCursor2  = *(unsigned short *)srcPixels;
        }
        break;
    case 3:
        stride3 = dstBitmap->stride;
        dstCursor3  = (unsigned char *)(ptrdiff_t)(y1 * stride3 + 3 * x1 + (int)(ptrdiff_t)dstBitmap->pixels);
        dx3 = x2 - x1;
        dy3 = y2 - y1;
        if (dx3) {
            if (dy3) {
                if (dx3 < 0 || dy3 < 0) {
                    if (dy3 < 0) {
                        if (dx3 < 0) {
                            if (-dx3 <= -dy3) {
                                cnt3_ULy = 1 - dy3;
                                err3_ULy  = -dy3 >> 1;
                                tex3_ULy  = -dy3;
                                while (1) {
                                    result = cnt3_ULy--;
                                    if (result <= 0) break;
                                    *dstCursor3 = *srcPixels; dstCursor3[1] = srcPixels[1]; dstCursor3[2] = srcPixels[2];
                                    dstCursor3 -= stride3;
                                    err3_ULy += dx3;
                                    if (err3_ULy < 0) { err3_ULy -= dy3; dstCursor3 -= 3; }
                                    tex3_ULy -= srcLength;
                                    while (tex3_ULy < 0) { tex3_ULy = tex3_ULy - dy3 + 1; srcPixels += 3; }
                                }
                            } else {
                                cnt3_ULx = 1 - dx3;
                                err3_ULx  = -dx3 >> 1;
                                tex3_ULx  = -dx3;
                                while (1) {
                                    v30    = cnt3_ULx;
                                    result = --cnt3_ULx;
                                    if (v30 <= 0) break;
                                    *dstCursor3 = *srcPixels; dstCursor3[1] = srcPixels[1]; dstCursor3[2] = srcPixels[2];
                                    dstCursor3 -= 3;
                                    err3_ULx += dy3;
                                    if (err3_ULx < 0) { err3_ULx -= dx3; dstCursor3 -= stride3; }
                                    tex3_ULx -= srcLength;
                                    while (tex3_ULx < 0) { tex3_ULx = tex3_ULx - dx3 + 1; srcPixels += 3; }
                                }
                            }
                        } else if (dx3 <= -dy3) {
                            cnt3_URy = 1 - dy3;
                            err3_URy  = -dy3 >> 1;
                            tex3_URy  = -dy3;
                            while (1) {
                                result = cnt3_URy--;
                                if (result <= 0) break;
                                *dstCursor3 = *srcPixels; dstCursor3[1] = srcPixels[1]; dstCursor3[2] = srcPixels[2];
                                dstCursor3 -= stride3;
                                err3_URy -= dx3;
                                if (err3_URy < 0) { err3_URy -= dy3; dstCursor3 += 3; }
                                tex3_URy -= srcLength;
                                while (tex3_URy < 0) { tex3_URy = tex3_URy - dy3 + 1; srcPixels += 3; }
                            }
                        } else {
                            cnt3_URx = dx3 + 1;
                            err3_URx  = dx3 >> 1;
                            tex3_URx  = dx3;
                            while (1) {
                                result = cnt3_URx--;
                                if (result <= 0) break;
                                *dstCursor3 = *srcPixels; dstCursor3[1] = srcPixels[1]; dstCursor3[2] = srcPixels[2];
                                dstCursor3 += 3;
                                err3_URx += dy3;
                                if (err3_URx < 0) { err3_URx += dx3; dstCursor3 -= stride3; }
                                tex3_URx -= srcLength;
                                while (tex3_URx < 0) { tex3_URx += dx3 + 1; srcPixels += 3; }
                            }
                        }
                    } else if (-dx3 <= dy3) {
                        cnt3_DLy = dy3 + 1;
                        err3_DLy  = dy3 >> 1;
                        tex3_DLy  = dy3;
                        while (1) {
                            v29    = cnt3_DLy;
                            result = --cnt3_DLy;
                            if (v29 <= 0) break;
                            *dstCursor3 = *srcPixels; dstCursor3[1] = srcPixels[1]; dstCursor3[2] = srcPixels[2];
                            dstCursor3 += stride3;
                            err3_DLy += dx3;
                            if (err3_DLy < 0) { err3_DLy += dy3; dstCursor3 -= 3; }
                            tex3_DLy -= srcLength;
                            while (tex3_DLy < 0) { tex3_DLy += dy3 + 1; srcPixels += 3; }
                        }
                    } else {
                        cnt3_DLx = 1 - dx3;
                        err3_DLx  = -dx3 >> 1;
                        tex3_DLx  = -dx3;
                        while (1) {
                            v28    = cnt3_DLx;
                            result = --cnt3_DLx;
                            if (v28 <= 0) break;
                            *dstCursor3 = *srcPixels; dstCursor3[1] = srcPixels[1]; dstCursor3[2] = srcPixels[2];
                            dstCursor3 -= 3;
                            err3_DLx -= dy3;
                            if (err3_DLx < 0) { err3_DLx -= dx3; dstCursor3 += stride3; }
                            tex3_DLx -= srcLength;
                            while (tex3_DLx < 0) { tex3_DLx = tex3_DLx - dx3 + 1; srcPixels += 3; }
                        }
                    }
                } else if (dx3 <= dy3) {
                    cnt3_DRy = dy3 + 1;
                    err3_DRy  = dy3 >> 1;
                    tex3_DRy  = dy3;
                    while (1) {
                        v27    = cnt3_DRy;
                        result = --cnt3_DRy;
                        if (v27 <= 0) break;
                        *dstCursor3 = *srcPixels; dstCursor3[1] = srcPixels[1]; dstCursor3[2] = srcPixels[2];
                        dstCursor3 += stride3;
                        err3_DRy -= dx3;
                        if (err3_DRy < 0) { err3_DRy += dy3; dstCursor3 += 3; }
                        tex3_DRy -= srcLength;
                        while (tex3_DRy < 0) { tex3_DRy += dy3 + 1; srcPixels += 3; }
                    }
                } else {
                    cnt3_DRx = dx3 + 1;
                    err3_DRx = dx3 >> 1;
                    tex3_DRx = dx3;
                    while (1) {
                        result = cnt3_DRx--;
                        if (result <= 0) break;
                        *dstCursor3 = *srcPixels; dstCursor3[1] = srcPixels[1]; dstCursor3[2] = srcPixels[2];
                        dstCursor3 += 3;
                        err3_DRx -= dy3;
                        if (err3_DRx < 0) { err3_DRx += dx3; dstCursor3 += stride3; }
                        tex3_DRx -= srcLength;
                        while (tex3_DRx < 0) { tex3_DRx += dx3 + 1; srcPixels += 3; }
                    }
                }
            } else if (dx3 < 0) {
                stepsL3 = dx3 - 1;
                cnt3_L  = -stepsL3;
                result = -stepsL3;
                tex3_L  = -stepsL3;
                while (1) {
                    v26 = cnt3_L--;
                    if (v26 <= 0) break;
                    *dstCursor3 = *srcPixels; dstCursor3[1] = srcPixels[1]; dstCursor3[2] = srcPixels[2];
                    result = (int)(ptrdiff_t)(dstCursor3 - 3);
                    dstCursor3 -= 3;
                    tex3_L -= srcLength;
                    while (tex3_L < 0) { result = tex3_L - stepsL3; tex3_L -= stepsL3; srcPixels += 3; }
                }
            } else {
                v187 = dx3 + 1;
                cnt3_R  = v187;
                result = v187;
                tex3_R  = v187;
                while (1) {
                    v25 = cnt3_R--;
                    if (v25 <= 0) break;
                    *dstCursor3 = *srcPixels; dstCursor3[1] = srcPixels[1]; dstCursor3[2] = srcPixels[2];
                    result = (int)(ptrdiff_t)(dstCursor3 + 3);
                    dstCursor3 += 3;
                    tex3_R -= srcLength;
                    while (tex3_R < 0) { tex3_R += v187; result = (int)(ptrdiff_t)(srcPixels + 3); srcPixels += 3; }
                }
            }
        } else if (dy3) {
            if (dy3 <= 0) {
                stepsU3 = dy3 - 1;
                cnt3_U  = -stepsU3;
                tex3_U  = -stepsU3;
                while (1) {
                    result = cnt3_U--;
                    if (result <= 0) break;
                    *dstCursor3 = *srcPixels; dstCursor3[1] = srcPixels[1]; dstCursor3[2] = srcPixels[2];
                    dstCursor3 -= stride3;
                    tex3_U -= srcLength;
                    while (tex3_U < 0) { tex3_U -= stepsU3; srcPixels += 3; }
                }
            } else {
                v199 = dy3 + 1;
                cnt3_D  = v199;
                tex3_D  = v199;
                while (1) {
                    result = cnt3_D--;
                    if (result <= 0) break;
                    *dstCursor3 = *srcPixels; dstCursor3[1] = srcPixels[1]; dstCursor3[2] = srcPixels[2];
                    dstCursor3 += stride3;
                    tex3_D -= srcLength;
                    while (tex3_D < 0) { tex3_D += v199; srcPixels += 3; }
                }
            }
        } else {
            *dstCursor3 = *srcPixels; dstCursor3[1] = srcPixels[1];
            result = (int)(ptrdiff_t)dstCursor3;
            dstCursor3[2] = srcPixels[2];
        }
        break;
    case 4:
        stride4 = dstBitmap->stride;
        dstCursor4 = (unsigned int *)(ptrdiff_t)(y1 * stride4 + (int)(ptrdiff_t)dstBitmap->pixels + 4 * x1);
        dx4 = x2 - x1;
        dy4 = y2 - y1;
        if (dx4) {
            if (dy4) {
                if (dx4 < 0 || dy4 < 0) {
                    if (dy4 < 0) {
                        if (dx4 < 0) {
                            if (-dx4 <= -dy4) {
                                cnt4_ULy = 1 - dy4;
                                err4_ULy = -dy4 >> 1;
                                result = -dy4;
                                tex4_ULy = -dy4;
                                while (1) {
                                    v38 = cnt4_ULy--;
                                    if (v38 <= 0) break;
                                    *dstCursor4 = *(unsigned int *)srcPixels;
                                    dstCursor4  = (unsigned int *)((char *)dstCursor4 - stride4);
                                    err4_ULy += dx4;
                                    if (err4_ULy < 0) { err4_ULy -= dy4; --dstCursor4; }
                                    result = tex4_ULy - srcLength;
                                    tex4_ULy -= srcLength;
                                    while (tex4_ULy < 0) { result = tex4_ULy - dy4 + 1; tex4_ULy = result; srcPixels += 4; }
                                }
                            } else {
                                cnt4_ULx = 1 - dx4;
                                err4_ULx = -dx4 >> 1;
                                tex4_ULx = -dx4;
                                while (1) {
                                    result = cnt4_ULx--;
                                    if (result <= 0) break;
                                    *dstCursor4-- = *(unsigned int *)srcPixels;
                                    err4_ULx += dy4;
                                    if (err4_ULx < 0) { err4_ULx -= dx4; dstCursor4 = (unsigned int *)((char *)dstCursor4 - stride4); }
                                    tex4_ULx -= srcLength;
                                    while (tex4_ULx < 0) { tex4_ULx = tex4_ULx - dx4 + 1; srcPixels += 4; }
                                }
                            }
                        } else if (dx4 <= -dy4) {
                            cnt4_URy = 1 - dy4;
                            err4_URy = -dy4 >> 1;
                            result = -dy4;
                            tex4_URy = -dy4;
                            while (1) {
                                v37 = cnt4_URy--;
                                if (v37 <= 0) break;
                                *dstCursor4 = *(unsigned int *)srcPixels;
                                result = (int)(ptrdiff_t)dstCursor4 - stride4;
                                dstCursor4 = (unsigned int *)((char *)dstCursor4 - stride4);
                                err4_URy -= dx4;
                                if (err4_URy < 0) { result = err4_URy - dy4; err4_URy -= dy4; ++dstCursor4; }
                                tex4_URy -= srcLength;
                                while (tex4_URy < 0) { tex4_URy = tex4_URy - dy4 + 1; result = (int)(ptrdiff_t)(srcPixels + 4); srcPixels += 4; }
                            }
                        } else {
                            cnt4_URx = dx4 + 1;
                            err4_URx = dx4 >> 1;
                            result = dx4;
                            tex4_URx = dx4;
                            while (1) {
                                v36 = cnt4_URx--;
                                if (v36 <= 0) break;
                                *dstCursor4 = *(unsigned int *)srcPixels;
                                result = (int)(ptrdiff_t)++dstCursor4;
                                err4_URx += dy4;
                                if (err4_URx < 0) {
                                    result = dx4 + err4_URx;
                                    err4_URx += dx4;
                                    dstCursor4 = (unsigned int *)((char *)dstCursor4 - stride4);
                                }
                                tex4_URx -= srcLength;
                                while (tex4_URx < 0) { tex4_URx += dx4 + 1; result = (int)(ptrdiff_t)(srcPixels + 4); srcPixels += 4; }
                            }
                        }
                    } else if (-dx4 <= dy4) {
                        cnt4_DLy = dy4 + 1;
                        err4_DLy = dy4 >> 1;
                        tex4_DLy = dy4;
                        while (1) {
                            result = cnt4_DLy--;
                            if (result <= 0) break;
                            *dstCursor4 = *(unsigned int *)srcPixels;
                            dstCursor4  = (unsigned int *)((char *)dstCursor4 + stride4);
                            err4_DLy += dx4;
                            if (err4_DLy < 0) { err4_DLy += dy4; --dstCursor4; }
                            tex4_DLy -= srcLength;
                            while (tex4_DLy < 0) { tex4_DLy += dy4 + 1; srcPixels += 4; }
                        }
                    } else {
                        cnt4_DLx = 1 - dx4;
                        err4_DLx = -dx4 >> 1;
                        tex4_DLx = -dx4;
                        while (1) {
                            result = cnt4_DLx--;
                            if (result <= 0) break;
                            *dstCursor4-- = *(unsigned int *)srcPixels;
                            err4_DLx -= dy4;
                            if (err4_DLx < 0) { err4_DLx -= dx4; dstCursor4 = (unsigned int *)((char *)dstCursor4 + stride4); }
                            tex4_DLx -= srcLength;
                            while (tex4_DLx < 0) { tex4_DLx = tex4_DLx - dx4 + 1; srcPixels += 4; }
                        }
                    }
                } else if (dx4 <= dy4) {
                    cnt4_DRy = dy4 + 1;
                    err4_DRy = dy4 >> 1;
                    tex4_DRy = dy4;
                    while (1) {
                        result = cnt4_DRy--;
                        if (result <= 0) break;
                        *dstCursor4 = *(unsigned int *)srcPixels;
                        dstCursor4  = (unsigned int *)((char *)dstCursor4 + stride4);
                        err4_DRy -= dx4;
                        if (err4_DRy < 0) { err4_DRy += dy4; ++dstCursor4; }
                        tex4_DRy -= srcLength;
                        while (tex4_DRy < 0) { tex4_DRy += dy4 + 1; srcPixels += 4; }
                    }
                } else {
                    cnt4_DRx = dx4 + 1;
                    err4_DRx = dx4 >> 1;
                    result = dx4;
                    tex4_DRx = dx4;
                    while (1) {
                        v35 = cnt4_DRx--;
                        if (v35 <= 0) break;
                        *dstCursor4 = *(unsigned int *)srcPixels;
                        result = (int)(ptrdiff_t)++dstCursor4;
                        err4_DRx -= dy4;
                        if (err4_DRx < 0) {
                            err4_DRx += dx4;
                            result = (int)(ptrdiff_t)dstCursor4 + stride4;
                            dstCursor4 = (unsigned int *)((char *)dstCursor4 + stride4);
                        }
                        tex4_DRx -= srcLength;
                        while (tex4_DRx < 0) { result = tex4_DRx; tex4_DRx += dx4 + 1; srcPixels += 4; }
                    }
                }
            } else if (dx4 < 0) {
                stepsL4 = dx4 - 1;
                cnt4_L  = -stepsL4;
                tex4_L  = -stepsL4;
                while (1) {
                    v34    = cnt4_L;
                    result = --cnt4_L;
                    if (v34 <= 0) break;
                    *dstCursor4-- = *(unsigned int *)srcPixels;
                    tex4_L -= srcLength;
                    while (tex4_L < 0) { tex4_L -= stepsL4; srcPixels += 4; }
                }
            } else {
                v190 = dx4 + 1;
                cnt4_R  = v190;
                tex4_R  = v190;
                while (1) {
                    v33    = cnt4_R;
                    result = --cnt4_R;
                    if (v33 <= 0) break;
                    *dstCursor4++ = *(unsigned int *)srcPixels;
                    tex4_R -= srcLength;
                    while (tex4_R < 0) { tex4_R += v190; srcPixels += 4; }
                }
            }
        } else if (dy4) {
            if (dy4 <= 0) {
                stepsU4 = dy4 - 1;
                cnt4_U  = -stepsU4;
                result = -stepsU4;
                tex4_U  = -stepsU4;
                while (1) {
                    v32 = cnt4_U--;
                    if (v32 <= 0) break;
                    *dstCursor4 = *(unsigned int *)srcPixels;
                    result = (int)(ptrdiff_t)dstCursor4 - stride4;
                    dstCursor4 = (unsigned int *)((char *)dstCursor4 - stride4);
                    tex4_U -= srcLength;
                    while (tex4_U < 0) { result = tex4_U - stepsU4; tex4_U -= stepsU4; srcPixels += 4; }
                }
            } else {
                v202 = dy4 + 1;
                cnt4_D  = v202;
                result = v202;
                tex4_D  = v202;
                while (1) {
                    v31 = cnt4_D--;
                    if (v31 <= 0) break;
                    *dstCursor4 = *(unsigned int *)srcPixels;
                    result = (int)(ptrdiff_t)dstCursor4 + stride4;
                    dstCursor4 = (unsigned int *)((char *)dstCursor4 + stride4);
                    tex4_D -= srcLength;
                    while (tex4_D < 0) { tex4_D += v202; result = (int)(ptrdiff_t)(srcPixels + 4); srcPixels += 4; }
                }
            }
        } else {
            result = *(int *)srcPixels;
            *dstCursor4   = *(unsigned int *)srcPixels;
        }
        break;
    default:
        return result;
    }
    return result;
}

