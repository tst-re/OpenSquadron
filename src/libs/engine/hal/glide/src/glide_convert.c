/**
 * @file glide_convert.c
 * @brief Glide-only pixel-format converters of the converter object file
 *        (0x57D9C0, 0x57DB50, 0x57F1B0). Documented in glide/convert.h.
 *
 * The shared converters of the same object file live in hal_convert.c, the
 * D3D-only ones in d3d_convert.c. hal_InvertAlphaOnConv_6D26FC is defined in
 * hal_convert.c.
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "glide/convert.h"

/** Alpha inversion flag (hal_convert.c). */
extern char hal_InvertAlphaOnConv_6D26FC;

/* ------------------------------------------------------------------ */
/*  glide_ConvPal4bppToIdxAlpha_57D9C0                                 */
/* ------------------------------------------------------------------ */

uint8_t *__fastcall glide_ConvPal4bppToIdxAlpha_57D9C0(uint8_t *dst,
                                                       uint16_t dstWidth,
                                                       uint16_t dstHeight,
                                                       uint8_t *src,
                                                       uint16_t srcWidth,
                                                       uint16_t srcHeight,
                                                       uint8_t *palette,
                                                       uint8_t *unusedColorKey) {
    uint8_t *result = dst;
    uint16_t evenWidth = (uint16_t)((srcWidth + 1) & 0xFFFE);
    uint16_t rowsWritten = 0;
    uint16_t texelsWritten;
    (void)unusedColorKey;

    if (srcHeight) {
        int rowsLeft = srcHeight;
        do {
            texelsWritten = 0;
            if (evenWidth) {
                unsigned int pairsLeft = ((unsigned int)evenWidth + 1) >> 1;
                texelsWritten = (uint16_t)(2 * pairsLeft);
                do {
                    uint8_t nibbleHi = (uint8_t)(*src >> 4);
                    uint8_t nibbleLo;
                    result[0] = nibbleHi;
                    result[1] = hal_InvertAlphaOnConv_6D26FC
                                ? (uint8_t)(0xFF - palette[4 * nibbleHi + 3])
                                : palette[4 * nibbleHi + 3];
                    nibbleLo = (uint8_t)(*src & 0xF);
                    ++src;
                    result[2] = nibbleLo;
                    result[3] = hal_InvertAlphaOnConv_6D26FC
                                ? (uint8_t)(0xFF - palette[4 * nibbleLo + 3])
                                : palette[4 * nibbleLo + 3];
                    result += 4;
                    --pairsLeft;
                } while (pairsLeft);
            }
            /* Row fill: repeat the last (index, alpha) pair out to dstWidth. */
            {
                uint8_t padIndex = result[-2];
                uint8_t padAlpha = result[-1];
                if (texelsWritten < dstWidth) {
                    int padLeft = dstWidth - texelsWritten;
                    do {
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
        if (rowsWritten < dstHeight) {
            int padRowsLeft = dstHeight - rowsWritten;
            do {
                memcpy(result, lastRow, rowBytes);
                result += 2 * dstWidth;
                --padRowsLeft;
            } while (padRowsLeft);
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  glide_ConvPal8bppToIdxAlpha_57DB50                                 */
/* ------------------------------------------------------------------ */

uint8_t *__fastcall glide_ConvPal8bppToIdxAlpha_57DB50(uint8_t *dst,
                                                       uint16_t dstWidth,
                                                       uint16_t dstHeight,
                                                       uint8_t *src,
                                                       uint16_t srcWidth,
                                                       uint16_t srcHeight,
                                                       uint8_t *palette,
                                                       uint8_t *unusedColorKey) {
    uint8_t *result = dst;
    uint16_t width = dstWidth;
    uint16_t rowsWritten = 0;
    uint16_t texelsWritten;
    (void)unusedColorKey;

    if (srcHeight) {
        int rowsLeft = srcHeight;
        do {
            texelsWritten = 0;
            if (srcWidth) {
                int texelsLeft = srcWidth;
                texelsWritten = srcWidth;
                do {
                    result[0] = *src;
                    result[1] = hal_InvertAlphaOnConv_6D26FC
                                ? (uint8_t)(0xFF - palette[4 * *src + 3])
                                : palette[4 * *src + 3];
                    ++src;
                    result += 2;
                    --texelsLeft;
                } while (texelsLeft);
                width = dstWidth;
            }
            {
                uint8_t padIndex = *(src - 1);
                uint8_t padAlpha = *(result - 1);
                if (texelsWritten < width) {
                    int padLeft = width - texelsWritten;
                    do {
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
        if (rowsWritten < dstHeight) {
            int padRowsLeft = dstHeight - rowsWritten;
            do {
                memcpy(result, lastRow, rowBytes);
                result += 2 * width;
                --padRowsLeft;
            } while (padRowsLeft);
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  glide_ConvRGB24toARGB1555_57F1B0                                   */
/* ------------------------------------------------------------------ */

uint8_t *__fastcall glide_ConvRGB24toARGB1555_57F1B0(uint8_t *dst,
                                                     uint16_t dstStride,
                                                     uint16_t dstHeight,
                                                     char *src,
                                                     uint16_t srcWidth,
                                                     uint16_t srcHeight) {
    uint8_t *dstCursor = dst;
    (void)dstHeight;

    if (!srcHeight) {
        return dst;
    }
    {
        int rowsLeft = srcHeight;
        do {
            uint16_t rowTexels = srcWidth;
            if (srcWidth) {
                int texelsLeft = srcWidth;
                do {
                    uint8_t red = (uint8_t)src[0];
                    uint8_t green = (uint8_t)src[1];
                    uint8_t blue = (uint8_t)src[2];
                    src += 3;
                    /* Low byte: 3:2:3 difference between the 5:6:5 expanded
                     * low bits and the real low bits. */
                    *dstCursor = (uint8_t)((((blue >> 5) - blue) & 7)
                                           | ((red & 0xE0) - 32 * red)
                                           | ((((green >> 3) & 0xF8) - 8 * green) & 0x18));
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
