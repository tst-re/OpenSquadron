/**
 * @file insane_bitmap.c
 * @brief INSANE Bitmap module -- module scaffold, Create / CreateEx /
 *        Free, and the median-cut palette quantiser (milestone 4.4a).
 *
 * Original source file: BITMAP.C (inside the insane library).
 *
 * Faithful port: the 13-case @ref bitmap_Create_50D2C7 switch, the
 * dual-use @c paletteIndex field in @ref bitmap_ColorBucket (weight
 * counter during quantization, output value for the optional @c a6
 * array afterwards), the unbounded recursion between
 * @ref bitmap_FindNearestColor_50163C and
 * @ref bitmap_FindNearestColorBrute_51C400 that fires only when
 * @ref bitmap_ColorRangeLUT_6A5F60 is NULL, and the fact that
 * @ref bitmap_Startup_50D237 logs a "Video Module: Cannot allocate
 * memory services." string even though the failing component is
 * BITMAP -- these are all preserved verbatim from the binary.
 *
 * Drawing / fill / blit / composite / format-conversion functions live
 * in sibling TUs added by sub-milestones 4.4b / 4.4c / 4.4d.
 */

#include <stddef.h>
#include <string.h>

#include "insane/bitmap.h"
#include "insane/memory.h"

#include "lecshare/lecshare.h"
#include "lecshare/log.h"

#include "internal/insane_bitmap_internal.h"

/* bitmap_InitAlphaLUT_44d lives in insane_bitmap_convert.c (4.4d);
 * the declaration reaches us through insane_bitmap_internal.h. */

/* ------------------------------------------------------------------ */
/*  Cross-TU globals (defined here, declared extern in internal.h).    */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable *bitmap_MemoryService_6B4810;
struct lec_share             *bitmap_Share_6B4814;
void                         *bitmap_Config_6B4818;
struct video_getbm_vtable    *bitmap_VideoService_6B481C;
struct bitmap_ColorBucket     bitmap_ColorBuckets_6B4988[BITMAP_COLOR_BUCKET_COUNT];
int                           bitmap_NumBuckets_6B8988;
unsigned int                  bitmap_SrcARGB_6B9E88[2560];
unsigned int                  bitmap_DstARGB_6BC688[2560];
int                           bitmap_depth_6BEE88;
int                           bitmap_TempBufferIndex_6BEE8C;
unsigned int                  bitmap_TempARGB_6BEE98[2560];
unsigned int                  bitmap_TempBuffer_728D00[2560];

/**
 * @brief Precomputed 1..8-bit channel masks: @c {0, 128, 192, 224,
 *        240, 248, 252, 254, 255, 0}.
 *
 * Index @c i returns a bitmask with the top @c i bits set -- used by
 * the format-conversion paths in 4.4d.
 *
 * Original: bitmap_ChannelMaskTable (bitmap.c @ 0x635CB0).
 */
int bitmap_ChannelMaskTable_635CB0[10] = {
    0, 128, 192, 224, 240, 248, 252, 254, 255, 0
};

struct bitmap_ColorRange *bitmap_ColorRangeLUT_6A5F60;

/* ------------------------------------------------------------------ */
/*  Service-name literals (writable; LecShare strips whitespace) and   */
/*  log / assertion strings.                                           */
/* ------------------------------------------------------------------ */

/* Duplicate LECMODULE=insane_bitmap and BITMAP=insane literals are a
 * MSVC 6 per-function pooling artefact in the original binary: Register
 * and Unregister each bind to their own copy of the literal. Preserved
 * verbatim so the port's .rdata footprint matches. */

static char LECMODULE_INSANE_BITMAP_REGISTER[] = "LECMODULE=insane_bitmap";  /* original @ 0x632ADC */
static char LECMODULE_INSANE_BITMAP_UNREGISTER[] = "LECMODULE=insane_bitmap";/* original @ 0x632B14 */
static char BITMAP_INSANE_REGISTER[] = "BITMAP=insane";                       /* original @ 0x632AF4 */
static char BITMAP_INSANE_UNREGISTER[] = "BITMAP=insane";                     /* original @ 0x632B04 */

static char MEMORY_WORKSPACE[] = "MEMORY.workspace";
static char VIDEO_GETBM[]      = "VIDEO.getbm";

/* FAITHFUL-PORT QUIRK: the original ships this diagnostic string with
 * the "Video Module:" prefix even though the failing component is the
 * BITMAP module. Likely a copy/paste from VIDEO's Startup in an
 * earlier codebase. Preserved verbatim. */
static char BITMAP_STARTUP_CANNOT_ALLOCATE_MEMORY[] =
    "Video Module: Cannot allocate memory services.";

/* Assertion labels reused by Create / CreateEx / Free. The original
 * emits 5 copies of the same path (one per function + one unused) due
 * to MSVC 6 per-function pooling; ours collapses to two -- the first
 * covers the four assertion sites, the second is the Alloc/Free label
 * argument. Collapsing the Alloc labels into a single constant is a
 * shared-rodata change, not a behavioural one. */
static char BITMAP_C_LOG_LABEL[]   = "F:\\btm\\INSANE\\source\\bitmap\\Bitmap.c";
static char BITMAP_C_ALLOC_LABEL[] = "F:\\btm\\INSANE\\source\\bitmap\\Bitmap.c";

/* ------------------------------------------------------------------ */
/*  Vtables (public API).                                              */
/* ------------------------------------------------------------------ */

/**
 * Original: bitmap_ModuleVtable (bitmap.c @ 0x632AC0).
 */
struct lec_module_vtable bitmap_ModuleVtable_632AC0 = {
    &bitmap_InitBitmapModule_50D1D0,
    &bitmap_Shutdown_50D211,
    &bitmap_Startup_50D237,
    (void (__cdecl *)(void))&bitmap_Cleanup_50D295
};

/**
 * Original: bitmap_BitmapVtable (bitmap.c @ 0x632AD0).
 */
struct insane_bitmap_vtable bitmap_BitmapVtable_632AD0 = {
    &bitmap_Create_50D2C7,
    &bitmap_CreateEx_50D91D,
    &bitmap_Free_50DAE8
};

/* ------------------------------------------------------------------ */
/*  Module Init / lifecycle.                                           */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_InitBitmapModule_50D1D0(struct lec_share *share, void *param) {
    bitmap_Share_6B4814  = share;
    bitmap_Config_6B4818 = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_BITMAP_REGISTER, &bitmap_ModuleVtable_632AC0);
    bitmap_Share_6B4814->RegisterService_50BB16(BITMAP_INSANE_REGISTER, &bitmap_BitmapVtable_632AD0);
    /* The shipped game binary bakes bitmap_AlphaLUT into .data; the
     * port generates it at module-Init time to avoid shipping a 64 KiB
     * binary resource. Layout and semantics match (row 0 = all zeros,
     * LUT[a][v] = (a * v) >> 8). See bitmap_InitAlphaLUT_44d and the
     * INSANE.md "preserved quirks" section for details. */
    bitmap_InitAlphaLUT_44d();
    return 0;
}

int bitmap_Shutdown_50D211(void) {
    bitmap_Share_6B4814->UnregisterService_50BBDE(BITMAP_INSANE_UNREGISTER);
    return bitmap_Share_6B4814->UnregisterService_50BBDE(LECMODULE_INSANE_BITMAP_UNREGISTER);
}

int bitmap_Startup_50D237(void) {
    bitmap_MemoryService_6B4810 = (struct memory_buffers_vtable *)
        bitmap_Share_6B4814->GetService_50BC78(MEMORY_WORKSPACE, bitmap_Config_6B4818);
    bitmap_VideoService_6B481C = (struct video_getbm_vtable *)
        bitmap_Share_6B4814->GetService_50BC78(VIDEO_GETBM, bitmap_Config_6B4818);
    if (bitmap_MemoryService_6B4810) {
        return 0;
    }
    bitmap_Share_6B4814->Printf_50C66C(BITMAP_STARTUP_CANNOT_ALLOCATE_MEMORY);
    return -1;
}

int bitmap_Cleanup_50D295(void) {
    int result = bitmap_Share_6B4814->ReleaseService_50BDBD(bitmap_MemoryService_6B4810);
    if (bitmap_VideoService_6B481C) {
        return bitmap_Share_6B4814->ReleaseService_50BDBD(bitmap_VideoService_6B481C);
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  Bitmap create / free.                                              */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_Create_50D2C7(struct insane_bitmap **outHandle, int width, int height,
                                 enum bitmap_pixel_format format) {
    int                   result;
    struct insane_bitmap *v5;
    int                   rBits;
    int                   gBits;
    struct insane_bitmap *v8;
    int                   bShiftValue;
    int                   rShiftValue;
    int                   bytesPerPixel;
    struct bitmap_Block  *block;
    int                   paletteEntries;

    paletteEntries = 0;
    switch (format) {
    case BITMAP_FMT_SCREEN:
        if (bitmap_VideoService_6B481C) {
            bytesPerPixel = bitmap_VideoService_6B481C->GetScreenBitmap()->bytesPerPixel;
            goto LABEL_11;
        }
        /* The binary's format literal is "%s, line %s:  Type %d not supported"
         * and it pushes the line number (0xBE) as an int for the %s, so
         * printing it would read from address 0xBE. The port uses %d for the
         * line number (a deliberate deviation that keeps the log safe). */
        lec_LogMessage_550950("%s, line %d:  Type %d not supported", BITMAP_C_LOG_LABEL, 0xBE, (int)format);
        return -1;
    case BITMAP_FMT_PAL8:
        goto LABEL_3;
    case BITMAP_FMT_PAL8_256:
        paletteEntries = 256;
LABEL_3:
        bytesPerPixel = 1;
        goto LABEL_11;
    case BITMAP_FMT_RGB555:
    case BITMAP_FMT_RGB565:
    case BITMAP_FMT_ARGB1555:
    case BITMAP_FMT_BGR555:
    case BITMAP_FMT_BGR565:
    case BITMAP_FMT_ABGR1555:
        bytesPerPixel = 2;
        goto LABEL_11;
    case BITMAP_FMT_RGB888:
    case BITMAP_FMT_BGR888:
        bytesPerPixel = 3;
        goto LABEL_11;
    case BITMAP_FMT_ARGB8888:
    case BITMAP_FMT_ABGR8888:
    case BITMAP_FMT_RGBA8888:
        bytesPerPixel = 4;
LABEL_11:
        block = (struct bitmap_Block *)bitmap_MemoryService_6B4810->Alloc_55032D(
                bytesPerPixel * height * width + 4 * paletteEntries + 92,
                BITMAP_C_ALLOC_LABEL,
                200);
        if (block != 0) {
            *outHandle = &block->bitmap;
            (*outHandle)->pixels = &block[1];
            (*outHandle)->width = width;
            (*outHandle)->stride = bytesPerPixel * width;
            (*outHandle)->height = height;
            (*outHandle)->bytesPerPixel = bytesPerPixel;
            (*outHandle)->field_1C = 0;
            (*outHandle)->field_18 = 0;
            switch (format) {
            case BITMAP_FMT_SCREEN:
                (*outHandle)->bitsPerPixel = bitmap_VideoService_6B481C->GetScreenBitmap()->bitsPerPixel;
                (*outHandle)->colorModel  = bitmap_VideoService_6B481C->GetScreenBitmap()->colorModel;
                v5    = bitmap_VideoService_6B481C->GetScreenBitmap();
                rBits = v5->rSlot.rBits;
                gBits = v5->gSlot.gBits;
                v8    = *outHandle;
                v8->rSlot.rBits = rBits;
                v8->gSlot.gBits = gBits;
                memcpy(&(*outHandle)->rSlot,
                       &bitmap_VideoService_6B481C->GetScreenBitmap()->rSlot,
                       0x30u);
                break;
            case BITMAP_FMT_PAL8:
                (*outHandle)->bitsPerPixel = 8;
                (*outHandle)->colorModel   = 0;
                (*outHandle)->gSlot.paletteEntries        = paletteEntries;
                (*outHandle)->rSlot.palette        = NULL;
                break;
            case BITMAP_FMT_PAL8_256:
                (*outHandle)->bitsPerPixel = 8;
                (*outHandle)->colorModel   = 0;
                (*outHandle)->gSlot.paletteEntries        = paletteEntries;
                (*outHandle)->rSlot.palette        = (struct hal_color_rgba *)&block[1];
                break;
            case BITMAP_FMT_RGB555:
            case BITMAP_FMT_BGR555:
                (*outHandle)->bitsPerPixel = 15;
                (*outHandle)->colorModel   = 1;
                (*outHandle)->rSlot.rBits        = 5;
                (*outHandle)->gSlot.gBits        = 5;
                (*outHandle)->bBits        = 5;
                (*outHandle)->rShift       = format != BITMAP_FMT_RGB555 ? 0 : 0xA;
                (*outHandle)->gShift       = 5;
                (*outHandle)->bShift       = format != BITMAP_FMT_RGB555 ? 0xA : 0;
                (*outHandle)->rLoss        = 3;
                (*outHandle)->gLoss        = 3;
                (*outHandle)->bLoss        = 3;
                break;
            case BITMAP_FMT_RGB565:
            case BITMAP_FMT_BGR565:
                (*outHandle)->bitsPerPixel = 16;
                (*outHandle)->colorModel   = 1;
                (*outHandle)->rSlot.rBits        = 5;
                (*outHandle)->gSlot.gBits        = 6;
                (*outHandle)->bBits        = 5;
                (*outHandle)->rShift       = format != BITMAP_FMT_RGB565 ? 0 : 0xB;
                (*outHandle)->gShift       = 5;
                (*outHandle)->bShift       = format != BITMAP_FMT_RGB565 ? 0xB : 0;
                (*outHandle)->rLoss        = 3;
                (*outHandle)->gLoss        = 2;
                (*outHandle)->bLoss        = 3;
                break;
            case BITMAP_FMT_RGB888:
            case BITMAP_FMT_BGR888:
                (*outHandle)->bitsPerPixel = 24;
                (*outHandle)->colorModel   = 1;
                (*outHandle)->rSlot.rBits        = 8;
                (*outHandle)->gSlot.gBits        = 8;
                (*outHandle)->bBits        = 8;
                (*outHandle)->rShift       = format != BITMAP_FMT_RGB888 ? 0 : 0x10;
                (*outHandle)->gShift       = 8;
                (*outHandle)->bShift       = format != BITMAP_FMT_RGB888 ? 0x10 : 0;
                (*outHandle)->rLoss        = 0;
                (*outHandle)->gLoss        = 0;
                (*outHandle)->bLoss        = 0;
                break;
            case BITMAP_FMT_ARGB1555:
            case BITMAP_FMT_ABGR1555:
                (*outHandle)->bitsPerPixel = 16;
                (*outHandle)->colorModel   = 2;
                (*outHandle)->rSlot.rBits        = 5;
                (*outHandle)->gSlot.gBits        = 5;
                (*outHandle)->bBits        = 5;
                (*outHandle)->aBits        = 1;
                (*outHandle)->rShift       = format != BITMAP_FMT_ARGB1555 ? 0 : 0xA;
                (*outHandle)->gShift       = 5;
                (*outHandle)->bShift       = format != BITMAP_FMT_ARGB1555 ? 0xA : 0;
                (*outHandle)->aShift       = 15;
                (*outHandle)->rLoss        = 3;
                (*outHandle)->gLoss        = 3;
                (*outHandle)->bLoss        = 3;
                (*outHandle)->aLoss        = 7;
                break;
            case BITMAP_FMT_ARGB8888:
            case BITMAP_FMT_ABGR8888:
            case BITMAP_FMT_RGBA8888:
                (*outHandle)->bitsPerPixel = 32;
                (*outHandle)->colorModel   = 2;
                (*outHandle)->rSlot.rBits        = 8;
                (*outHandle)->gSlot.gBits        = 8;
                (*outHandle)->bBits        = 8;
                (*outHandle)->aBits        = 8;
                if (format == BITMAP_FMT_ARGB8888) {
                    rShiftValue = 16;
                } else {
                    rShiftValue = format != BITMAP_FMT_ABGR8888 ? 0x18 : 0;
                }
                (*outHandle)->rShift = rShiftValue;
                (*outHandle)->gShift = format != BITMAP_FMT_RGBA8888 ? 8 : 16;
                if (format == BITMAP_FMT_ARGB8888) {
                    bShiftValue = 0;
                } else {
                    bShiftValue = format != BITMAP_FMT_ARGB8888 ? 8 : 16;   /* always 8 here: formats 11 and 12 */
                }
                (*outHandle)->bShift = bShiftValue;
                (*outHandle)->aShift = format != BITMAP_FMT_RGBA8888 ? 0x18 : 0;
                (*outHandle)->rLoss  = 0;
                (*outHandle)->gLoss  = 0;
                (*outHandle)->bLoss  = 0;
                (*outHandle)->aLoss  = 0;
                break;
            default:
                break;
            }
            result = 0;
        } else {
            result = -101;
        }
        break;
    default:
        /* Same note as above: the binary passes the line number (0xC4) as an
         * int for a %s; the port prints it with %d. */
        lec_LogMessage_550950("%s, line %d:  Type %d not supported", BITMAP_C_LOG_LABEL, 0xC4, (int)format);
        result = -1;
        break;
    }
    return result;
}

int __cdecl bitmap_CreateEx_50D91D(struct insane_bitmap **outHandle, int width, int height,
                                   int colorModel, int bytesPerPixel, int bitsPerPixel,
                                   const struct insane_bitmap_format *formatDesc) {
    struct bitmap_Block *block;
    int                  paletteEntries;
    int                 *p_rBits;

    paletteEntries = 0;
    if (!colorModel) {
        paletteEntries = formatDesc->gBits;
    }
    block = (struct bitmap_Block *)bitmap_MemoryService_6B4810->Alloc_55032D(
            bytesPerPixel * height * width + 4 * paletteEntries + 92,
            BITMAP_C_ALLOC_LABEL,
            354);
    if (block == 0) {
        return -101;
    }
    *outHandle = &block->bitmap;
    (*outHandle)->pixels        = &block[1];
    (*outHandle)->width         = width;
    (*outHandle)->stride        = bytesPerPixel * width;
    (*outHandle)->height        = height;
    (*outHandle)->bytesPerPixel = bytesPerPixel;
    (*outHandle)->bitsPerPixel  = bitsPerPixel;
    (*outHandle)->field_1C      = 0;
    (*outHandle)->field_18      = 0;
    (*outHandle)->colorModel    = colorModel;
    switch (colorModel) {
    case 0:
        (*outHandle)->gSlot.paletteEntries = paletteEntries;
        (*outHandle)->rSlot.palette = (struct hal_color_rgba *)&block[1];
        break;
    case 1:
    case 3:
    case 5:
        memcpy(&(*outHandle)->rSlot, formatDesc, 0x24u);
        break;
    case 2:
    case 4:
    case 6:
        memcpy(&(*outHandle)->rSlot, formatDesc, 0x30u);
        break;
    case 7:
        p_rBits = (int *)&(*outHandle)->rSlot;
        *p_rBits    = formatDesc->rBits;
        p_rBits[1]  = formatDesc->gBits;
        p_rBits[2]  = formatDesc->bBits;
        break;
    default:
        return 0;
    }
    return 0;
}

int __cdecl bitmap_Free_50DAE8(struct insane_bitmap **handlePtr) {
    int result;

    /* &(*handlePtr)[-1].aShift is handle - 8: the start of the bitmap_Block.
     * MEMORY.workspace.Free returns void; the original casts the slot to an
     * int-returning prototype and keeps whatever EAX holds. */
    result = (int)&(*handlePtr)[-1].aShift;
    if (*handlePtr != (struct insane_bitmap *)8) {
        result = ((int (__cdecl *)(void *, const char *, int))bitmap_MemoryService_6B4810->Free_550477)(
                    &(*handlePtr)[-1].aShift,
                    BITMAP_C_ALLOC_LABEL,
                    446);
    }
    *handlePtr = 0;
    return result;
}

/* ------------------------------------------------------------------ */
/*  Color quantization / palette lookup.                               */
/* ------------------------------------------------------------------ */

int __cdecl bitmap_FindNearestColor_50163C(const struct hal_color_rgba *palette, int paletteOffset,
                                           int paletteSize, int r, int g, int b) {
    if (bitmap_ColorRangeLUT_6A5F60) {
        return bitmap_LookupColorRange_51CA71(bitmap_ColorRangeLUT_6A5F60, 256,
                                              (unsigned char)r,
                                              (unsigned char)g,
                                              (unsigned char)b);
    }
    return bitmap_FindNearestColorBrute_51C400(palette, paletteOffset, paletteSize, r, g, b);
}

int __cdecl bitmap_FindNearestColorBrute_51C400(const struct hal_color_rgba *palette, int paletteOffset,
                                                int paletteSize, int r, int g, int b) {
    return bitmap_FindNearestColor_50163C(palette, paletteOffset, paletteSize, r, g, b);
}

int __cdecl bitmap_LookupColorRange_51CA71(const struct bitmap_ColorRange *lut, int count,
                                           unsigned char r, unsigned char g, unsigned char b) {
    while (count--) {
        if (r >= (int)lut->min[0]
         && r <= (int)lut->max[0]
         && g >= (int)lut->min[1]
         && g <= (int)lut->max[1]
         && b >= (int)lut->min[2]
         && b <= (int)lut->max[2]) {
            return lut->index;
        }
        ++lut;
    }
    return 0;
}

/** @brief Recomputes the statistics of one median-cut box. */
void __cdecl bitmap_UpdateBucketStats_51CB26(struct bitmap_ColorBucket *bucket,
                                             const struct hal_color_rgba *pixels, int pixelCount,
                                             int *weights) {
    int    j;
    double sumSq[3];
    int    i;
    double sum[3];

    for (i = 0; i < 3; ++i) {
        sum[i]   = 0.0;
        sumSq[i] = 0.0;
        bucket->sqError[i] = 0.0;
    }
    bucket->weightSum = 0;
    for (j = 0; j < pixelCount; ++j) {
        if (weights[j]
         && pixels->r >= bucket->min[0] && pixels->r < bucket->max[0]
         && pixels->g >= bucket->min[1] && pixels->g < bucket->max[1]
         && pixels->b >= bucket->min[2] && pixels->b < bucket->max[2]) {
            bucket->weightSum += weights[j];
            for (i = 0; i < 3; ++i) {
                sum[i]   = (double)*(&pixels->r + i) * (double)weights[j] + sum[i];
                sumSq[i] = (double)*(&pixels->r + i) * (double)*(&pixels->r + i)
                           * (double)weights[j] + sumSq[i];
            }
        }
        ++pixels;
    }
    if (bucket->weightSum) {
        for (i = 0; i < 3; ++i) {
            bucket->rep[i] = (int)(((double)bucket->weightSum + sum[i] - 1.0)
                                   / (double)bucket->weightSum);
            bucket->sqError[i] = sumSq[i] - (double)bucket->weightSum
                                          * (double)bucket->rep[i]
                                          * (double)bucket->rep[i];
        }
    } else {
        for (i = 0; i < 3; ++i) {
            bucket->sqError[i] = -1.0;   /* empty box */
        }
    }
}

/** @brief Splits the box with the largest squared error into two. */
void __cdecl bitmap_SplitLargestBucket_51CD7E(struct bitmap_ColorBucket *buckets,
                                              int bucketCount,
                                              const struct hal_color_rgba *pixels,
                                              int pixelCount, int *weights) {
    int    channel;
    int    boxIdx;
    int    i;
    int    j;
    double maxError;

    boxIdx   = 0;
    channel  = 0;
    maxError = 0.0;
    for (i = 0; i < bucketCount; ++i) {
        if (buckets[i].weightSum) {
            for (j = 0; j < 3; ++j) {
                if (buckets[i].sqError[j] > maxError) {
                    maxError = buckets[i].sqError[j];
                    boxIdx   = i;
                    channel  = j;
                }
            }
        }
    }
    memcpy(&buckets[bucketCount], &buckets[boxIdx], sizeof(struct bitmap_ColorBucket));
    buckets[boxIdx].max[channel]       = buckets[boxIdx].rep[channel];
    buckets[bucketCount].min[channel]  = buckets[boxIdx].max[channel];
    bitmap_UpdateBucketStats_51CB26(&buckets[boxIdx],      pixels, pixelCount, weights);
    bitmap_UpdateBucketStats_51CB26(&buckets[bucketCount], pixels, pixelCount, weights);
}

void __cdecl bitmap_SubdivideColorSpace_51C61D(const struct hal_color_rgba *pixels, int *weights,
                                               int pixelCount, int bucketCount,
                                               struct hal_color_rgba *outPalette,
                                               int *outWeightSums) {
    struct bitmap_ColorBucket swapTmp;
    int                       lumaA;
    int                       swapped;
    int                       lumaB;
    int                       j;
    int                       i;

    for (i = 0; i < 3; ++i) {
        bitmap_ColorBuckets_6B4988[0].min[i] = 0;
        bitmap_ColorBuckets_6B4988[0].max[i] = 256;
    }
    bitmap_UpdateBucketStats_51CB26(&bitmap_ColorBuckets_6B4988[0], pixels, pixelCount, weights);
    for (bitmap_NumBuckets_6B8988 = 1; bitmap_NumBuckets_6B8988 < bucketCount; ++bitmap_NumBuckets_6B8988) {
        bitmap_SplitLargestBucket_51CD7E(bitmap_ColorBuckets_6B4988, bitmap_NumBuckets_6B8988,
                                         pixels, pixelCount, weights);
    }
    do {
        swapped = 0;
        for (j = 0; j < bucketCount - 1; ++j) {
            lumaA = 5 * bitmap_ColorBuckets_6B4988[j].rep[1]
                  + 3 * bitmap_ColorBuckets_6B4988[j].rep[0]
                  + 2 * bitmap_ColorBuckets_6B4988[j].rep[2];
            lumaB = 5 * bitmap_ColorBuckets_6B4988[j + 1].rep[1]
                  + 3 * bitmap_ColorBuckets_6B4988[j + 1].rep[0]
                  + 2 * bitmap_ColorBuckets_6B4988[j + 1].rep[2];
            if (lumaA > lumaB) {
                memcpy(&swapTmp, &bitmap_ColorBuckets_6B4988[j], sizeof(swapTmp));
                memcpy(&bitmap_ColorBuckets_6B4988[j],
                       &bitmap_ColorBuckets_6B4988[j + 1],
                       sizeof(struct bitmap_ColorBucket));
                memcpy(&bitmap_ColorBuckets_6B4988[j + 1], &swapTmp,
                       sizeof(struct bitmap_ColorBucket));
                swapped = 1;
            }
        }
    } while (swapped);
    for (j = 0; j < bucketCount; ++j) {
        if (outPalette) {
            outPalette[j].r = (unsigned char)bitmap_ColorBuckets_6B4988[j].rep[0];
            outPalette[j].g = (unsigned char)bitmap_ColorBuckets_6B4988[j].rep[1];
            outPalette[j].b = (unsigned char)bitmap_ColorBuckets_6B4988[j].rep[2];
        }
        if (outWeightSums) {
            outWeightSums[j] = bitmap_ColorBuckets_6B4988[j].weightSum;
        }
    }
}

int __cdecl bitmap_BuildColorRangeLUT_51C842(struct bitmap_ColorRange *lut,
                                             const struct hal_color_rgba *palette,
                                             int offset, int count) {
    int j;
    int weights[BITMAP_SUBDIVIDE_SCRATCH_INT_COUNT];
    int i;
    int g;
    int r;
    int b;

    for (i = 0; i < BITMAP_SUBDIVIDE_SCRATCH_INT_COUNT; ++i) {
        weights[i] = 10;
    }
    bitmap_SubdivideColorSpace_51C61D(&palette[offset], weights, count, count, NULL, NULL);
    for (i = 0; i < count; ++i) {
        for (j = 0; j < count; ++j) {
            r = palette[offset + j].r;
            g = palette[offset + j].g;
            b = palette[offset + j].b;
            if (r >= bitmap_ColorBuckets_6B4988[i].min[0]
             && r <  bitmap_ColorBuckets_6B4988[i].max[0]
             && g >= bitmap_ColorBuckets_6B4988[i].min[1]
             && g <  bitmap_ColorBuckets_6B4988[i].max[1]
             && b >= bitmap_ColorBuckets_6B4988[i].min[2]
             && b <  bitmap_ColorBuckets_6B4988[i].max[2]) {
                lut[i].index = (unsigned char)(j + offset);
                break;
            }
        }
        lut[i].min[0] = (unsigned char)bitmap_ColorBuckets_6B4988[i].min[0];
        lut[i].min[1] = (unsigned char)bitmap_ColorBuckets_6B4988[i].min[1];
        lut[i].min[2] = (unsigned char)bitmap_ColorBuckets_6B4988[i].min[2];
        lut[i].count  = (unsigned char)count;
        lut[i].max[0] = (unsigned char)(bitmap_ColorBuckets_6B4988[i].max[0] - 1);
        lut[i].max[1] = (unsigned char)(bitmap_ColorBuckets_6B4988[i].max[1] - 1);
        lut[i].max[2] = (unsigned char)((unsigned char)bitmap_ColorBuckets_6B4988[i].max[2] - 1);
    }
    return 0;
}

void __cdecl bitmap_ApplyColorIntensity_51D12D(struct hal_color_rgba *dst, int count,
                                               int contrast, int brightness,
                                               const struct hal_color_rgba *src) {
    unsigned char blue;
    unsigned char green;
    unsigned char red;
    int           i;
    int           rawR;
    int           rawG;
    int           rawB;

    for (i = 0; i < count; ++i) {
        rawR = brightness + (contrast + 128) * src[i].r / 128 - contrast;
        if (rawR <= 255) {
            red = rawR < 0 ? (unsigned char)0 : (unsigned char)rawR;
        } else {
            red = 0xFFu;
        }
        dst[i].r = red;
        rawG = brightness + (contrast + 128) * src[i].g / 128 - contrast;
        if (rawG <= 255) {
            green = rawG < 0 ? (unsigned char)0 : (unsigned char)rawG;
        } else {
            green = 0xFFu;
        }
        dst[i].g = green;
        rawB = brightness + (contrast + 128) * src[i].b / 128 - contrast;
        if (rawB <= 255) {
            blue = rawB < 0 ? (unsigned char)0 : (unsigned char)rawB;
        } else {
            blue = 0xFFu;
        }
        dst[i].b = blue;
        dst[i].a = src[i].a;
    }
}
