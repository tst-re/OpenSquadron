/**
 * @file hal_convert.c
 * @brief HAL pixel-format converters: texture and palette transcoders for
 *        the D3D and Glide texture paths (converter object file,
 *        0x57C8D0 .. 0x57F430).
 *
 * This file holds the converters both backends call and the three only the
 * Glide path calls. The ones only the D3D path calls are in
 * hal_convert_rgb.c.
 *
 * The functions are plain pixel-data transforms; none of them dispatches
 * through the backend vtable. Class names in the function names follow the
 * source texel layout (I4, I8, IA44, IA88, Pal4bpp, Pal8bpp, ARGB1555, RGB24,
 * RGBA32). Every function is documented in hal/convert.h.
 *
 * hal_InvertAlphaOnConv_6D26FC is defined here and written by
 * hal_SetInvertAlphaOnConv_57C8D0. Converters that read it invert only the
 * alpha texels they name; key alpha and blend-plane alpha are never inverted.
 *
 * hal_ConvRGBA32_16bpp_57F430 is a __userpurge function in the original (EDX
 * = dstStride, ECX = dst, EBX scratch). Here it takes dstStride and dst as
 * the two __fastcall register parameters and unusedEbx as a stack dword.
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "hal/convert.h"
#include "hal/types.h"

#include "gsys/memory.h"

#include "internal/hal_convert_internal.h"

/** Alpha inversion flag (hal.c bss @ 0x6D26FC). */
char hal_InvertAlphaOnConv_6D26FC;

/* ------------------------------------------------------------------ */
/*  hal_SetInvertAlphaOnConv_57C8D0                                    */
/* ------------------------------------------------------------------ */

void __fastcall hal_SetInvertAlphaOnConv_57C8D0(char invertAlpha) {
    hal_InvertAlphaOnConv_6D26FC = invertAlpha;
}

/* ------------------------------------------------------------------ */
/*  hal_UpscaleTexture_57C8E0                                          */
/* ------------------------------------------------------------------ */

uint8_t *__fastcall hal_UpscaleTexture_57C8E0(char *srcPlane,
                                              uint16_t dstWidth,
                                              uint16_t dstHeight,
                                              char scaleExponent,
                                              char planeFormat) {
    unsigned int width  = dstWidth;
    unsigned int height = dstHeight;
    uint8_t *dstPlane   = (uint8_t *)gsys_Malloc_5846F0(width * height, 0);
    uint8_t *dstCursor  = dstPlane;
    char *srcCursor     = srcPlane;
    /* shl by CL: the count is taken mod 32. Nothing compares scale with
     * dstWidth or dstHeight. */
    unsigned int scale  = 1u << ((unsigned char)scaleExponent & 31);
    unsigned int rowY   = 0;
    unsigned int colX;
    unsigned int copiesLeft;

    if ((planeFormat & 1) == 0) {
        /* 8-bit plane: each source byte is replicated scale times
         * horizontally, then the row scale - 1 times vertically. */
        if (height) {
            do {
                for (colX = 0; colX < width; colX += scale) {
                    uint8_t planeByte = (uint8_t)*srcCursor++;
                    if (scale) {
                        memset(dstCursor, planeByte, scale);
                        dstCursor += scale;
                    }
                }
                if (scale != 1) {
                    copiesLeft = scale - 1;
                    do {
                        memcpy(dstCursor, dstCursor - width, width);
                        dstCursor += width;
                        --copiesLeft;
                    } while (copiesLeft);
                }
                rowY += scale;
            } while (rowY < height);
        }
    } else if (height) {
        /* Nibble-packed plane: two output values per source byte, high
         * nibble first, n -> n | n << 4. */
        do {
            for (colX = 0; colX < width; colX += 2 * scale) {
                uint8_t hiNibble = (uint8_t)((uint8_t)*srcCursor >> 4);
                uint8_t loNibble;
                if (scale) {
                    memset(dstCursor, (uint8_t)(hiNibble | (16 * hiNibble)), scale);
                    dstCursor += scale;
                }
                loNibble = (uint8_t)(*srcCursor++ & 0xF);
                if (scale) {
                    memset(dstCursor, (uint8_t)(loNibble | (16 * loNibble)), scale);
                    dstCursor += scale;
                }
            }
            if (scale != 1) {
                copiesLeft = scale - 1;
                do {
                    memcpy(dstCursor, dstCursor - width, width);
                    dstCursor += width;
                    --copiesLeft;
                } while (copiesLeft);
            }
            rowY += scale;
        } while (rowY < height);
    }
    return dstPlane;
}

/* ------------------------------------------------------------------ */
/*  hal_ConvI4_Lum8_57CAE0                                             */
/* ------------------------------------------------------------------ */

char *__fastcall hal_ConvI4_Lum8_57CAE0(char *dst,
                                        uint16_t dstStride,
                                        uint16_t dstHeight,
                                        char *src,
                                        uint16_t srcWidth,
                                        uint16_t srcHeight,
                                        char *colorKey,
                                        char flags) {
    char *result = dst;
    uint16_t evenWidth = (uint16_t)((srcWidth + 1) & 0xFFFE);
    (void)dstHeight;

    if ((flags & 8) != 0) {
        if (colorKey) {
            /* Two bytes per texel: n8, then key alpha. */
            uint8_t keyNibble = (uint8_t)(*(uint8_t *)colorKey >> 4);
            if (srcHeight) {
                uint16_t rows = srcHeight;
                do {
                    if (evenWidth) {
                        uint32_t pairs = ((uint32_t)evenWidth + 1) >> 1;
                        do {
                            uint8_t hi = (uint8_t)(*(uint8_t *)src >> 4);
                            uint8_t lo;
                            result[0] = (char)(hi | (uint8_t)(16 * hi));
                            result[1] = (char)-(uint8_t)(keyNibble != hi);
                            lo = (uint8_t)(*(uint8_t *)src & 0xF);
                            ++src;
                            result[2] = (char)(lo | (uint8_t)(16 * lo));
                            result[3] = (char)-(uint8_t)(keyNibble != lo);
                            result += 4;
                            --pairs;
                        } while (pairs);
                    }
                    result += 2 * (dstStride - evenWidth);
                    --rows;
                } while (rows);
            }
        } else if ((flags & 4) != 0) {
            /* Two bytes per texel: n8, then n8 (0xFF - n8 with the invert
             * flag) for both texels of a pair. */
            if (srcHeight) {
                uint16_t rows = srcHeight;
                do {
                    if (evenWidth) {
                        uint32_t pairs = ((uint32_t)evenWidth + 1) >> 1;
                        do {
                            uint8_t hi = (uint8_t)(*(uint8_t *)src >> 4);
                            uint8_t hiRep = (uint8_t)(hi | (uint8_t)(16 * hi));
                            uint8_t lo;
                            uint8_t loRep;
                            result[0] = (char)hiRep;
                            result[1] = (char)(hal_InvertAlphaOnConv_6D26FC
                                               ? (uint8_t)(0xFF - hiRep)
                                               : hiRep);
                            lo = (uint8_t)(*(uint8_t *)src & 0xF);
                            loRep = (uint8_t)(lo | (uint8_t)(16 * lo));
                            ++src;
                            result[2] = (char)loRep;
                            result[3] = (char)(hal_InvertAlphaOnConv_6D26FC
                                               ? (uint8_t)(0xFF - loRep)
                                               : loRep);
                            result += 4;
                            --pairs;
                        } while (pairs);
                    }
                    result += 2 * (dstStride - evenWidth);
                    --rows;
                } while (rows);
            }
        } else if (srcHeight) {
            /* One byte per texel, stride not doubled. */
            uint16_t rows = srcHeight;
            do {
                if (evenWidth) {
                    uint32_t pairs = ((uint32_t)evenWidth + 1) >> 1;
                    do {
                        uint8_t hi = (uint8_t)(*(uint8_t *)src >> 4);
                        uint8_t lo;
                        result[0] = (char)(hi | (uint8_t)(16 * hi));
                        lo = (uint8_t)(*(uint8_t *)src & 0xF);
                        ++src;
                        result[1] = (char)(lo | (uint8_t)(16 * lo));
                        result += 2;
                        --pairs;
                    } while (pairs);
                }
                result += dstStride - evenWidth;
                --rows;
            } while (rows);
        }
    } else if (colorKey) {
        /* One byte per texel: n | 0xF0 unless n equals the key nibble. */
        uint8_t keyNibble = (uint8_t)(*(uint8_t *)colorKey >> 4);
        if (srcHeight) {
            uint16_t rows = srcHeight;
            do {
                if (evenWidth) {
                    uint32_t pairs = ((uint32_t)evenWidth + 1) >> 1;
                    do {
                        uint8_t hi = (uint8_t)(*(uint8_t *)src >> 4);
                        uint8_t lo;
                        result[0] = (char)(hi | (uint8_t)((keyNibble != hi) ? 0xF0 : 0));
                        lo = (uint8_t)(*(uint8_t *)src & 0xF);
                        ++src;
                        result[1] = (char)(lo | (uint8_t)((keyNibble != lo) ? 0xF0 : 0));
                        result += 2;
                        --pairs;
                    } while (pairs);
                }
                result += dstStride - evenWidth;
                --rows;
            } while (rows);
        }
    } else if ((flags & 4) != 0) {
        /* One byte per texel; only the second texel of each pair is inverted. */
        if (srcHeight) {
            uint16_t rows = srcHeight;
            do {
                if (evenWidth) {
                    uint32_t pairs = ((uint32_t)evenWidth + 1) >> 1;
                    do {
                        uint8_t hi = (uint8_t)(*(uint8_t *)src >> 4);
                        uint8_t lo;
                        uint8_t loRep;
                        result[0] = (char)(hi | (uint8_t)(16 * hi));
                        lo = (uint8_t)(*(uint8_t *)src & 0xF);
                        loRep = (uint8_t)(lo | (uint8_t)(16 * lo));
                        ++src;
                        result[1] = (char)(hal_InvertAlphaOnConv_6D26FC
                                           ? (uint8_t)(0xFF - loRep)
                                           : loRep);
                        result += 2;
                        --pairs;
                    } while (pairs);
                }
                result += dstStride - evenWidth;
                --rows;
            } while (rows);
        }
    } else if (srcHeight) {
        /* One byte per texel, n8 only. */
        uint16_t rows = srcHeight;
        do {
            if (evenWidth) {
                uint32_t pairs = ((uint32_t)evenWidth + 1) >> 1;
                do {
                    uint8_t hi = (uint8_t)(*(uint8_t *)src >> 4);
                    uint8_t lo;
                    result[0] = (char)(hi | (uint8_t)(16 * hi));
                    lo = (uint8_t)(*(uint8_t *)src & 0xF);
                    ++src;
                    result[1] = (char)(lo | (uint8_t)(16 * lo));
                    result += 2;
                    --pairs;
                } while (pairs);
            }
            result += dstStride - evenWidth;
            --rows;
        } while (rows);
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  hal_ConvI4Blend_Lum8_57CE90                                        */
/* ------------------------------------------------------------------ */

uint8_t *__fastcall hal_ConvI4Blend_Lum8_57CE90(uint8_t *dst,
                                                uint16_t dstStride,
                                                uint16_t dstHeight,
                                                uint8_t *src,
                                                uint16_t srcWidth,
                                                uint16_t srcHeight,
                                                int alphaPlaneFormat,
                                                struct hal_blend_source *blendSource) {
    uint8_t *alphaPlane;
    uint8_t *alphaCursor;
    uint16_t evenWidth;
    (void)dstHeight;

    alphaPlane = hal_UpscaleTexture_57C8E0((char *)blendSource->alphaPlane,
                                           srcWidth, srcHeight,
                                           (char)blendSource->scaleExponent,
                                           (char)alphaPlaneFormat);
    alphaCursor = alphaPlane;
    evenWidth = (uint16_t)((srcWidth + 1) & 0xFFFE);
    if (srcHeight) {
        int rowsLeft = srcHeight;
        do {
            if (evenWidth) {
                unsigned int pairsLeft = ((unsigned int)evenWidth + 1) >> 1;
                do {
                    uint8_t intensityLo;
                    dst[0] = (uint8_t)((*src >> 4) | (16 * (*src >> 4)));
                    dst[1] = *alphaCursor;
                    intensityLo = (uint8_t)((*src & 0xF) | (16 * (*src & 0xF)));
                    ++src;
                    dst[2] = intensityLo;
                    dst[3] = alphaCursor[1];
                    dst += 4;
                    alphaCursor += 2;
                    --pairsLeft;
                } while (pairsLeft);
            }
            dst += 2 * (dstStride - evenWidth);
            --rowsLeft;
        } while (rowsLeft);
    }
    gsys_free_584960(alphaPlane);
    return dst;
}

/* ------------------------------------------------------------------ */
/*  hal_ConvPal4bppToIdxCkey_57D780                                    */
/* ------------------------------------------------------------------ */

uint8_t *__fastcall hal_ConvPal4bppToIdxCkey_57D780(uint8_t *dst,
                                                    uint16_t dstStride,
                                                    uint16_t dstHeight,
                                                    uint8_t *src,
                                                    uint16_t srcWidth,
                                                    uint16_t srcHeight,
                                                    uint8_t *palette,
                                                    uint8_t *colorKey) {
    uint8_t *result = dst;
    uint16_t evenWidth = (uint16_t)((srcWidth + 1) & 0xFFFE);
    (void)dstHeight;

    if (colorKey) {
        /* (index, alpha) pairs; alpha = 0 when the palette entry equals the key. */
        if (srcHeight) {
            int rowsLeft = srcHeight;
            do {
                if (evenWidth) {
                    unsigned int pairsLeft = ((unsigned int)evenWidth + 1) >> 1;
                    do {
                        uint8_t nibbleHi = (uint8_t)(*src >> 4);
                        uint8_t *palHi = &palette[2 * nibbleHi + nibbleHi];
                        uint8_t nibbleLo;
                        uint8_t *palLo;
                        result[0] = nibbleHi;
                        result[1] = (palHi[0] == colorKey[0]
                                     && palHi[1] == colorKey[1]
                                     && palHi[2] == colorKey[2])
                                    ? 0 : (uint8_t)0xFF;
                        nibbleLo = (uint8_t)(*src & 0xF);
                        palLo = &palette[2 * nibbleLo + nibbleLo];
                        ++src;
                        result[2] = nibbleLo;
                        result[3] = (palLo[0] == colorKey[0]
                                     && palLo[1] == colorKey[1]
                                     && palLo[2] == colorKey[2])
                                    ? 0 : (uint8_t)0xFF;
                        result += 4;
                        --pairsLeft;
                    } while (pairsLeft);
                }
                result += 2 * (dstStride - evenWidth);
                --rowsLeft;
            } while (rowsLeft);
        }
    } else if (srcHeight) {
        /* One index byte per texel. */
        int rowsIdx = srcHeight;
        do {
            if (evenWidth) {
                unsigned int pairsIdx = ((unsigned int)evenWidth + 1) >> 1;
                do {
                    result[0] = (uint8_t)(*src >> 4);
                    result[1] = (uint8_t)(*src & 0xF);
                    result += 2;
                    ++src;
                    --pairsIdx;
                } while (pairsIdx);
            }
            result += dstStride - evenWidth;
            --rowsIdx;
        } while (rowsIdx);
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  hal_ConvPal4bppToIdxAlpha_57D9C0                                   */
/* ------------------------------------------------------------------ */

uint8_t *__fastcall hal_ConvPal4bppToIdxAlpha_57D9C0(uint8_t *dst, uint16_t dstWidth, uint16_t dstHeight, uint8_t *src,
                                                     uint16_t srcWidth, uint16_t srcHeight, uint8_t *palette,
                                                     uint8_t *unusedColorKey)
{
    uint8_t *result = dst;
    uint16_t evenWidth = (uint16_t)((srcWidth + 1) & 0xFFFE);
    uint16_t rowsWritten = 0;
    uint16_t texelsWritten;
    (void)unusedColorKey;

    if (srcHeight)
    {
        int rowsLeft = srcHeight;
        do
        {
            texelsWritten = 0;
            if (evenWidth)
            {
                unsigned int pairsLeft = ((unsigned int)evenWidth + 1) >> 1;
                texelsWritten = (uint16_t)(2 * pairsLeft);
                do
                {
                    uint8_t nibbleHi = (uint8_t)(*src >> 4);
                    uint8_t nibbleLo;
                    result[0] = nibbleHi;
                    result[1] = hal_InvertAlphaOnConv_6D26FC ? (uint8_t)(0xFF - palette[4 * nibbleHi + 3])
                                                             : palette[4 * nibbleHi + 3];
                    nibbleLo = (uint8_t)(*src & 0xF);
                    ++src;
                    result[2] = nibbleLo;
                    result[3] = hal_InvertAlphaOnConv_6D26FC ? (uint8_t)(0xFF - palette[4 * nibbleLo + 3])
                                                             : palette[4 * nibbleLo + 3];
                    result += 4;
                    --pairsLeft;
                } while (pairsLeft);
            }
            /* Row fill: repeat the last (index, alpha) pair out to dstWidth. */
            {
                uint8_t padIndex = result[-2];
                uint8_t padAlpha = result[-1];
                if (texelsWritten < dstWidth)
                {
                    int padLeft = dstWidth - texelsWritten;
                    do
                    {
                        result[0] = padIndex;
                        result[1] = padAlpha;
                        result += 2;
                        --padLeft;
                    } while (padLeft);
                }
            }
            --rowsLeft;
        } while (rowsLeft);
        rowsWritten = srcHeight;
    }

    /* Rows srcHeight..dstHeight-1 copy the last row. */
    {
        unsigned int rowBytes = (unsigned int)(2 * dstWidth);
        uint8_t *lastRow = &result[-(ptrdiff_t)rowBytes];
        if (rowsWritten < dstHeight)
        {
            int padRowsLeft = dstHeight - rowsWritten;
            do
            {
                memcpy(result, lastRow, rowBytes);
                result += 2 * dstWidth;
                --padRowsLeft;
            } while (padRowsLeft);
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  hal_ConvPal8bppToIdxAlpha_57DB50                                   */
/* ------------------------------------------------------------------ */

uint8_t *__fastcall hal_ConvPal8bppToIdxAlpha_57DB50(uint8_t *dst, uint16_t dstWidth, uint16_t dstHeight, uint8_t *src,
                                                     uint16_t srcWidth, uint16_t srcHeight, uint8_t *palette,
                                                     uint8_t *unusedColorKey)
{
    uint8_t *result = dst;
    uint16_t width = dstWidth;
    uint16_t rowsWritten = 0;
    uint16_t texelsWritten;
    (void)unusedColorKey;

    if (srcHeight)
    {
        int rowsLeft = srcHeight;
        do
        {
            texelsWritten = 0;
            if (srcWidth)
            {
                int texelsLeft = srcWidth;
                texelsWritten = srcWidth;
                do
                {
                    result[0] = *src;
                    result[1] =
                        hal_InvertAlphaOnConv_6D26FC ? (uint8_t)(0xFF - palette[4 * *src + 3]) : palette[4 * *src + 3];
                    ++src;
                    result += 2;
                    --texelsLeft;
                } while (texelsLeft);
                width = dstWidth;
            }
            {
                uint8_t padIndex = *(src - 1);
                uint8_t padAlpha = *(result - 1);
                if (texelsWritten < width)
                {
                    int padLeft = width - texelsWritten;
                    do
                    {
                        result[0] = padIndex;
                        result[1] = padAlpha;
                        result += 2;
                        --padLeft;
                    } while (padLeft);
                }
            }
            --rowsLeft;
        } while (rowsLeft);
        rowsWritten = srcHeight;
    }

    /* Rows srcHeight..dstHeight-1 copy the last row. */
    {
        unsigned int rowBytes = (unsigned int)(2 * width);
        uint8_t *lastRow = &result[-(ptrdiff_t)rowBytes];
        if (rowsWritten < dstHeight)
        {
            int padRowsLeft = dstHeight - rowsWritten;
            do
            {
                memcpy(result, lastRow, rowBytes);
                result += 2 * width;
                --padRowsLeft;
            } while (padRowsLeft);
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  hal_ConvPal8bppToIdxCkey_57DC70                                    */
/* ------------------------------------------------------------------ */

char *__fastcall hal_ConvPal8bppToIdxCkey_57DC70(char *dst,
                                                 uint16_t dstWidth,
                                                 uint16_t dstHeight,
                                                 char *src,
                                                 uint16_t srcWidth,
                                                 uint16_t srcHeight,
                                                 uint8_t *palette,
                                                 uint8_t *colorKey) {
    uint16_t rowsWritten = 0;

    if (colorKey) {
        /* Two bytes per texel: (index, alpha). */
        if (srcHeight) {
            int rowsLeft = srcHeight;
            /* CL starts as the low byte of the src pointer and survives
             * across rows; it pads a row only when no texel was read. */
            uint8_t lastIndex = (uint8_t)(uintptr_t)src;
            do {
                uint16_t texelsWritten = 0;
                if (srcWidth) {
                    int texelsLeft = srcWidth;
                    texelsWritten = srcWidth;
                    do {
                        uint8_t *palEntry;
                        lastIndex = (uint8_t)*src;
                        dst[0] = (char)lastIndex;
                        ++src;
                        palEntry = &palette[2 * lastIndex + lastIndex];
                        dst[1] = (palEntry[0] == colorKey[0]
                                  && palEntry[1] == colorKey[1]
                                  && palEntry[2] == colorKey[2])
                                 ? (char)0 : (char)-1;
                        dst += 2;
                        --texelsLeft;
                    } while (texelsLeft);
                }
                {
                    char padAlpha = dst[-1];
                    if (texelsWritten < dstWidth) {
                        int padLeft = dstWidth - texelsWritten;
                        do {
                            dst[0] = (char)lastIndex;
                            dst[1] = padAlpha;
                            dst += 2;
                            --padLeft;
                        } while (padLeft);
                    }
                }
                --rowsLeft;
            } while (rowsLeft);
            rowsWritten = srcHeight;
        }
        /* Rows srcHeight..dstHeight-1 copy the last row. */
        {
            unsigned int rowBytes = (unsigned int)(2 * dstWidth);
            char *lastRow = &dst[-(ptrdiff_t)rowBytes];
            if (rowsWritten < dstHeight) {
                int padRows = dstHeight - rowsWritten;
                do {
                    memcpy(dst, lastRow, rowBytes);
                    dst += 2 * dstWidth;
                    --padRows;
                } while (padRows);
            }
        }
        return dst;
    }

    /* One byte per texel. */
    if (srcHeight) {
        int rowsLeftPlain = srcHeight;
        rowsWritten = srcHeight;
        do {
            uint16_t colsPlain = 0;
            if (srcWidth) {
                int texelsLeftPlain = srcWidth;
                colsPlain = srcWidth;
                do {
                    *dst++ = *src++;
                    --texelsLeftPlain;
                } while (texelsLeftPlain);
            }
            if (colsPlain < dstWidth) {
                unsigned int padCount = dstWidth - colsPlain;
                memset(dst, (uint8_t)*(src - 1), padCount);
                dst += padCount;
            }
            --rowsLeftPlain;
        } while (rowsLeftPlain);
    }
    {
        unsigned int rowBytesPlain = dstWidth;
        char *lastRowPlain = &dst[-(ptrdiff_t)dstWidth];
        if (rowsWritten < dstHeight) {
            int padRowsPlain = dstHeight - rowsWritten;
            do {
                memcpy(dst, lastRowPlain, rowBytesPlain);
                dst += rowBytesPlain;
                --padRowsPlain;
            } while (padRowsPlain);
        }
    }
    return dst;
}

/* ------------------------------------------------------------------ */
/*  hal_ConvIA44_LumAlpha4_57DEA0                                      */
/* ------------------------------------------------------------------ */

uint8_t *__fastcall hal_ConvIA44_LumAlpha4_57DEA0(uint8_t *dst,
                                                  uint16_t dstWidth,
                                                  uint16_t dstHeight,
                                                  uint8_t *src,
                                                  uint16_t srcWidth,
                                                  uint16_t srcHeight,
                                                  uint8_t *unusedColorKey) {
    uint8_t *srcCursor = src;
    uint16_t width = dstWidth;
    (void)unusedColorKey;

    if (!hal_InvertAlphaOnConv_6D26FC) {
        uint16_t rowsWritten = 0;
        if (srcHeight) {
            int rowsLeft = srcHeight;
            rowsWritten = srcHeight;
            do {
                uint16_t cols = 0;
                if (srcWidth) {
                    int texelsLeft = srcWidth;
                    cols = srcWidth;
                    do {
                        uint8_t srcByte = *srcCursor++;
                        *dst++ = (uint8_t)((16 * srcByte) | (srcByte >> 4));
                        --texelsLeft;
                    } while (texelsLeft);
                }
                if (cols < width) {
                    unsigned int padCount = width - cols;
                    memset(dst, *(dst - 1), padCount);
                    dst += padCount;
                }
                --rowsLeft;
            } while (rowsLeft);
        }
        {
            uint8_t *lastRow = &dst[-(ptrdiff_t)width];
            if (rowsWritten < dstHeight) {
                int padRows = dstHeight - rowsWritten;
                do {
                    memcpy(dst, lastRow, width);
                    dst += width;
                    --padRows;
                } while (padRows);
            }
        }
        return dst;
    }

    /* Alpha nibble (low) inverted before the nibble swap. */
    {
        uint16_t rowsWrittenInv = 0;
        if (srcHeight) {
            int rowsLeftInv = srcHeight;
            rowsWrittenInv = srcHeight;
            do {
                uint16_t colsInv = 0;
                if (srcWidth) {
                    int texelsInv = srcWidth;
                    colsInv = srcWidth;
                    do {
                        uint8_t srcByteInv = (uint8_t)(*srcCursor++ ^ 0xF);
                        *dst++ = (uint8_t)((16 * srcByteInv) | (srcByteInv >> 4));
                        --texelsInv;
                    } while (texelsInv);
                }
                if (colsInv < width) {
                    unsigned int padInv = width - colsInv;
                    memset(dst, *(dst - 1), padInv);
                    dst += padInv;
                }
                --rowsLeftInv;
            } while (rowsLeftInv);
        }
        {
            uint8_t *lastRowInv = &dst[-(ptrdiff_t)width];
            if (rowsWrittenInv < dstHeight) {
                int padRowsInv = dstHeight - rowsWrittenInv;
                do {
                    memcpy(dst, lastRowInv, width);
                    dst += width;
                    --padRowsInv;
                } while (padRowsInv);
            }
        }
        return dst;
    }
}

/* ------------------------------------------------------------------ */
/*  hal_ConvI8_Lum8_57E200                                             */
/* ------------------------------------------------------------------ */

uint8_t *__fastcall hal_ConvI8_Lum8_57E200(uint8_t *dst,
                                           uint16_t dstWidth,
                                           uint16_t dstHeight,
                                           uint8_t *src,
                                           uint16_t srcWidth,
                                           uint16_t srcHeight,
                                           uint8_t *colorKey,
                                           char flags) {
    uint8_t *result = dst;

    if (colorKey) {
        /* (i, key alpha) pairs; no padding, no row replication. */
        if (srcHeight) {
            int rowsKey = srcHeight;
            do {
                if (srcWidth) {
                    int texelsKey = srcWidth;
                    do {
                        uint8_t intensityKey = *src;
                        result[0] = intensityKey;
                        result[1] = (uint8_t)-(uint8_t)(*colorKey != intensityKey);
                        result += 2;
                        ++src;
                        --texelsKey;
                    } while (texelsKey);
                }
                result += 2 * (dstWidth - srcWidth);
                --rowsKey;
            } while (rowsKey);
        }
    } else if ((flags & 4) != 0) {
        /* (i, i) pairs; rows filled to dstWidth with the last pair, then
         * rows copied up to dstHeight. */
        uint16_t rowsWritten = 0;
        if (srcHeight) {
            int rowsLeft = srcHeight;
            rowsWritten = srcHeight;
            do {
                uint16_t texelsWritten = 0;
                if (srcWidth) {
                    int texelsLeft = srcWidth;
                    texelsWritten = srcWidth;
                    do {
                        uint8_t intensity = *src++;
                        result[0] = intensity;
                        result[1] = intensity;
                        result += 2;
                        --texelsLeft;
                    } while (texelsLeft);
                }
                {
                    uint8_t padByte = result[-1];
                    if (texelsWritten < dstWidth) {
                        int padLeft = dstWidth - texelsWritten;
                        do {
                            result[0] = padByte;
                            result[1] = padByte;
                            result += 2;
                            --padLeft;
                        } while (padLeft);
                    }
                }
                --rowsLeft;
            } while (rowsLeft);
        }
        {
            unsigned int rowBytes = (unsigned int)(2 * dstWidth);
            uint8_t *lastRow = &result[-(ptrdiff_t)rowBytes];
            if (rowsWritten < dstHeight) {
                int padRowsLeft = dstHeight - rowsWritten;
                do {
                    memcpy(result, lastRow, rowBytes);
                    result += 2 * dstWidth;
                    --padRowsLeft;
                } while (padRowsLeft);
            }
        }
    } else if (srcHeight) {
        /* One byte per texel, stride dstWidth. */
        int rowsL8 = srcHeight;
        do {
            if (srcWidth) {
                int texelsL8 = srcWidth;
                do {
                    *result++ = *src++;
                    --texelsL8;
                } while (texelsL8);
            }
            result += dstWidth - srcWidth;
            --rowsL8;
        } while (rowsL8);
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  hal_ConvI8Blend_Lum8_57E3A0                                        */
/* ------------------------------------------------------------------ */

uint8_t *__fastcall hal_ConvI8Blend_Lum8_57E3A0(uint8_t *dst,
                                                uint16_t dstStride,
                                                uint16_t dstHeight,
                                                uint8_t *src,
                                                uint16_t srcWidth,
                                                uint16_t srcHeight,
                                                int alphaPlaneFormat,
                                                struct hal_blend_source *blendSource) {
    uint8_t *alphaPlane;
    uint8_t *alphaCursor;
    (void)dstHeight;

    alphaPlane = hal_UpscaleTexture_57C8E0((char *)blendSource->alphaPlane,
                                           srcWidth, srcHeight,
                                           (char)blendSource->scaleExponent,
                                           (char)alphaPlaneFormat);
    alphaCursor = alphaPlane;
    if (srcHeight) {
        int rowsLeft = srcHeight;
        do {
            if (srcWidth) {
                int texelsLeft = srcWidth;
                do {
                    dst[0] = *src;
                    ++src;
                    dst[1] = *alphaCursor;
                    dst += 2;
                    ++alphaCursor;
                    --texelsLeft;
                } while (texelsLeft);
            }
            dst += 2 * (dstStride - srcWidth);
            --rowsLeft;
        } while (rowsLeft);
    }
    gsys_free_584960(alphaPlane);
    return dst;
}

/* ------------------------------------------------------------------ */
/*  hal_ConvIA88_Lum8_57E920                                           */
/* ------------------------------------------------------------------ */

uint16_t *__fastcall hal_ConvIA88_Lum8_57E920(uint16_t *dst,
                                              uint16_t dstStride,
                                              uint16_t dstHeight,
                                              int16_t *src,
                                              uint16_t srcWidth,
                                              uint16_t srcHeight,
                                              uint8_t *unusedColorKey) {
    uint16_t *result = dst;
    (void)dstHeight;
    (void)unusedColorKey;

    if (hal_InvertAlphaOnConv_6D26FC) {
        if (srcHeight) {
            int rowsInv = srcHeight;
            do {
                if (srcWidth) {
                    int texelsInv = srcWidth;
                    do {
                        /* xor with 0xFF flips the low byte: the first source
                         * byte (intensity), not the alpha byte. */
                        uint16_t texelInv = (uint16_t)(*src++ ^ 0xFF);
                        *result++ = texelInv;
                        --texelsInv;
                    } while (texelsInv);
                }
                --rowsInv;
                result += dstStride - srcWidth;
            } while (rowsInv);
        }
    } else if (srcHeight) {
        int rowsLeft = srcHeight;
        do {
            if (srcWidth) {
                int texelsLeft = srcWidth;
                do {
                    uint16_t texel = (uint16_t)*src++;
                    *result++ = texel;
                    --texelsLeft;
                } while (texelsLeft);
            }
            --rowsLeft;
            result += dstStride - srcWidth;
        } while (rowsLeft);
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  hal_ConvARGB1555_16bpp_57E9E0                                      */
/* ------------------------------------------------------------------ */

char *__fastcall hal_ConvARGB1555_16bpp_57E9E0(char *dst,
                                               uint16_t dstWidth,
                                               uint16_t dstHeight,
                                               uint16_t *src,
                                               uint16_t srcWidth,
                                               uint16_t srcHeight,
                                               char rShift, char rBits,
                                               char gShift, char gBits,
                                               char bShift, char bBits,
                                               char aShift, char aBits,
                                               uint8_t *colorKey,
                                               int alphaPlaneFormat,
                                               struct hal_blend_source *blendSource) {
    char *result = dst;
    uint8_t *alphaPlane = NULL;
    uint8_t *alphaCursor = NULL;
    uint16_t rowsWritten = 0;

    if ((alphaPlaneFormat & 3) != 0) {
        /* The plane covers the source texels: the arguments named
         * dstWidth/dstHeight in the signature of the binary are the source
         * dimensions (srcWidth/srcHeight here). */
        alphaPlane = hal_UpscaleTexture_57C8E0((char *)blendSource->alphaPlane,
                                               srcWidth, srcHeight,
                                               (char)blendSource->scaleExponent,
                                               (char)alphaPlaneFormat);
        alphaCursor = alphaPlane;
    }

    if (srcHeight) {
        int rowsLeft = srcHeight;
        rowsWritten = srcHeight;
        do {
            uint16_t texelsWritten = 0;
            if (srcWidth) {
                int texelsLeft = srcWidth;
                texelsWritten = srcWidth;
                do {
                    uint16_t texelWord = *src;
                    uint8_t red5   = (uint8_t)((texelWord >> 10) & 0x1F);
                    uint8_t green5 = (uint8_t)((texelWord >> 5)  & 0x1F);
                    uint8_t blue5  = (uint8_t)(texelWord        & 0x1F);
                    uint8_t red8   = (uint8_t)((red5 << 3) | (red5 >> 2));
                    uint8_t green8 = (uint8_t)((green5 << 3) | (green5 >> 2));
                    uint8_t blue8  = (uint8_t)((blue5 << 3) | (blue5 >> 2));
                    uint8_t alpha;
                    if (colorKey) {
                        alpha = (red8 == colorKey[0] && green8 == colorKey[1]
                                 && blue8 == colorKey[2]) ? 0 : (uint8_t)0xFF;
                    } else {
                        if ((alphaPlaneFormat & 3) != 0) {
                            alpha = *alphaCursor++;
                        } else {
                            alpha = (texelWord & 0x8000) ? (uint8_t)0xFF : 0;
                        }
                        if (hal_InvertAlphaOnConv_6D26FC) {
                            alpha = (uint8_t)(0xFF - alpha);
                        }
                    }
                    {
                        uint32_t packed =
                            ((uint32_t)(uint8_t)(red8 >> (8 - rBits)) << rShift)
                          | ((uint32_t)(uint8_t)(green8 >> (8 - gBits)) << gShift)
                          | ((uint32_t)(uint8_t)(blue8 >> (8 - bBits)) << bShift)
                          | ((uint32_t)(uint8_t)(alpha >> (8 - aBits)) << aShift);
                        *(uint16_t *)result = (uint16_t)packed;
                    }
                    result += 2;
                    ++src;
                    --texelsLeft;
                } while (texelsLeft);
            }
            if (texelsWritten < dstWidth) {
                uint16_t padWord = *(uint16_t *)(result - 2);
                int padLeft = dstWidth - texelsWritten;
                do {
                    *(uint16_t *)result = padWord;
                    result += 2;
                    --padLeft;
                } while (padLeft);
            }
            --rowsLeft;
        } while (rowsLeft);
    }

    /* Rows srcHeight..dstHeight-1 copy the last row. */
    {
        unsigned int rowBytes = (unsigned int)(2 * dstWidth);
        char *lastRow = &result[-(ptrdiff_t)rowBytes];
        if (rowsWritten < dstHeight) {
            int padRowsLeft = dstHeight - rowsWritten;
            do {
                memcpy(result, lastRow, rowBytes);
                result += rowBytes;
                --padRowsLeft;
            } while (padRowsLeft);
        }
    }

    if ((alphaPlaneFormat & 3) != 0) {
        gsys_free_584960(alphaPlane);
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  hal_ConvRGB24_16bpp_57EFA0                                         */
/* ------------------------------------------------------------------ */

char *__fastcall hal_ConvRGB24_16bpp_57EFA0(char *dst,
                                            uint16_t dstWidth,
                                            uint16_t dstHeight,
                                            uint8_t *src,
                                            uint16_t srcWidth,
                                            uint16_t srcHeight,
                                            char rShift, char rBits,
                                            char gShift, char gBits,
                                            char bShift, char bBits,
                                            char aShift, char aBits,
                                            uint8_t *colorKey) {
    uint16_t rowsWritten = 0;

    if (srcHeight) {
        int rowsLeft = srcHeight;
        rowsWritten = srcHeight;
        do {
            uint16_t texelsWritten = 0;
            if (srcWidth) {
                int texelsLeft = srcWidth;
                texelsWritten = srcWidth;
                do {
                    uint8_t red = src[0];
                    uint8_t green = src[1];
                    uint8_t blue = src[2];
                    uint8_t alpha;
                    if (colorKey) {
                        alpha = (red == colorKey[0] && green == colorKey[1]
                                 && blue == colorKey[2]) ? 0 : (uint8_t)0xFF;
                    } else {
                        alpha = hal_InvertAlphaOnConv_6D26FC ? 0 : (uint8_t)0xFF;
                    }
                    src += 3;
                    {
                        uint32_t packed =
                            ((uint32_t)(uint8_t)(red >> (8 - rBits)) << rShift)
                          | ((uint32_t)(uint8_t)(green >> (8 - gBits)) << gShift)
                          | ((uint32_t)(uint8_t)(blue >> (8 - bBits)) << bShift)
                          | ((uint32_t)(uint8_t)(alpha >> (8 - aBits)) << aShift);
                        *(uint16_t *)dst = (uint16_t)packed;
                    }
                    dst += 2;
                    --texelsLeft;
                } while (texelsLeft);
            }
            if (texelsWritten < dstWidth) {
                uint16_t padWord = *(uint16_t *)(dst - 2);
                int padCount = dstWidth - texelsWritten;
                do {
                    *(uint16_t *)dst = padWord;
                    dst += 2;
                    --padCount;
                } while (padCount);
            }
            --rowsLeft;
        } while (rowsLeft);
    }

    /* Rows srcHeight..dstHeight-1 copy the last row. */
    {
        unsigned int rowBytes = (unsigned int)(2 * dstWidth);
        char *lastRow = &dst[-(ptrdiff_t)rowBytes];
        if (rowsWritten < dstHeight) {
            int padRowsLeft = dstHeight - rowsWritten;
            do {
                memcpy(dst, lastRow, rowBytes);
                dst += rowBytes;
                --padRowsLeft;
            } while (padRowsLeft);
        }
    }
    return dst;
}

/* ------------------------------------------------------------------ */
/*  hal_ConvRGB24toARGB1555_57F1B0                                     */
/* ------------------------------------------------------------------ */

uint8_t *__fastcall hal_ConvRGB24toARGB1555_57F1B0(uint8_t *dst, uint16_t dstStride, uint16_t dstHeight, char *src,
                                                   uint16_t srcWidth, uint16_t srcHeight)
{
    uint8_t *dstCursor = dst;
    (void)dstHeight;

    if (!srcHeight)
    {
        return dst;
    }
    {
        int rowsLeft = srcHeight;
        do
        {
            uint16_t rowTexels = srcWidth;
            if (srcWidth)
            {
                int texelsLeft = srcWidth;
                do
                {
                    uint8_t red = (uint8_t)src[0];
                    uint8_t green = (uint8_t)src[1];
                    uint8_t blue = (uint8_t)src[2];
                    src += 3;
                    /* Low byte: 3:2:3 difference between the 5:6:5 expanded
                     * low bits and the real low bits. */
                    *dstCursor = (uint8_t)((((blue >> 5) - blue) & 7) | ((red & 0xE0) - 32 * red) |
                                           ((((green >> 3) & 0xF8) - 8 * green) & 0x18));
                    dstCursor[1] = 0x80;
                    dstCursor += 2;
                    --texelsLeft;
                } while (texelsLeft);
                rowTexels = srcWidth;
            }
            dstCursor += 2 * (dstStride - rowTexels);
            --rowsLeft;
        } while (rowsLeft);
    }
    return dstCursor;
}

/* ------------------------------------------------------------------ */
/*  hal_ConvRGBA32_16bpp_57F430                                        */
/* ------------------------------------------------------------------ */

char *__fastcall hal_ConvRGBA32_16bpp_57F430(uint16_t dstStride,
                                             char *dst,
                                             int unusedEbx,
                                             int dstHeight,
                                             uint8_t *src,
                                             uint16_t srcWidth,
                                             uint16_t srcHeight,
                                             char rShift, char rBits,
                                             char gShift, char gBits,
                                             char bShift, char bBits,
                                             uint8_t aShift, char aBits,
                                             uint8_t *unusedColorKey) {
    (void)unusedEbx;
    (void)unusedColorKey;

    /* Guard: a texture that is larger than its picture keeps what was in its memory in the original. It is filled with
       the last texel of each row and the last row, as the other converters do. */
    if (srcWidth && srcHeight)
    {
        int rowsLeft = srcHeight;
        do {
            if (srcWidth) {
                int texelsLeft = srcWidth;
                do {
                    uint8_t red = src[0];
                    uint8_t green = src[1];
                    uint8_t blue = src[2];
                    uint8_t alpha = hal_InvertAlphaOnConv_6D26FC
                                    ? (uint8_t)(0xFF - src[3])
                                    : src[3];
                    src += 4;
                    {
                        uint32_t packed =
                            ((uint32_t)(uint8_t)(red >> (8 - rBits)) << rShift)
                          | ((uint32_t)(uint8_t)(green >> (8 - gBits)) << gShift)
                          | ((uint32_t)(uint8_t)(blue >> (8 - bBits)) << bShift)
                          | ((uint32_t)(uint8_t)(alpha >> (8 - aBits)) << aShift);
                        *(uint16_t *)dst = (uint16_t)packed;
                    }
                    dst += 2;
                    --texelsLeft;
                } while (texelsLeft);
            }

            for (int i = srcWidth; i < dstStride; ++i)
            {
                memcpy(dst, dst - 2, 2);
                dst += 2;
            }

            --rowsLeft;
        } while (rowsLeft);

        for (int row = srcHeight; row < (uint16_t)dstHeight; ++row)
        {
            memcpy(dst, dst - 2 * dstStride, 2u * dstStride);
            dst += 2 * dstStride;
        }
    }
    return dst;
}
