/**
 * @file d3d_convert.c
 * @brief Direct3D-side texture pixel converters of the shared converter object file
 *        (0x57C8E0..0x5812B3).
 *
 * The object file holds two families: the hal_Conv* converters (kept in hal_convert.c of the
 * hal library) and the 25 d3d_Conv* converters in this file, listed in address order
 * 0x57CF50..0x581030. Original source file unknown; the only caller is
 * d3d_ConvertPixels_571210 (d3d_texture.c).
 *
 * Source classes (texture format & 0xF): 0 CI4 (high nibble first, 16-entry palette),
 * 1 CI8, 2 ARGB1555 word, 3 RGB24 (format bit 15: RGBA32), 4 I4 (bit 15: IA44),
 * 5 I8 (bit 15: IA88). Format flags 0x800 / 0x400 select a separate blend alpha plane that
 * hal_UpscaleTexture_57C8E0 expands (mode 1 packed 4-bit, mode 2 8-bit); 0x2000 derives the
 * alpha from the intensity; 0x4000 selects a colour key.
 *
 * Destination classes (d3d_texture_format.type): 0 DDPF_PALETTEINDEXED4, 1 DDPF_PALETTEINDEXED8,
 * 2 RGB16, 3 RGB32, 5 DDPF_LUMINANCE (gShift/gBits describe the luminance mask, aShift/aBits
 * the alpha mask; the d3d Lum4 converters serve gBits == 4, the hal converters the rest).
 *
 * Common frame: __fastcall with ecx = dst and edx = dstStride (texels per row =
 * texWidth >> mip); stack: dstHeight, src, srcWidth, srcHeight, rShift, rBits, gShift, gBits,
 * bShift, bBits, aShift, aBits, then a per-variant tail. Channels are packed as
 * (c8 >> (8 - xBits)) << xShift. Each converter returns the destination cursor after the last
 * texel it wrote. The 16/32-bit variants (except 57CF50, 57D150) pad each row
 * with its last texel and replicate the last row up to dstHeight; they read dst[-1] and the
 * row above even for zero-sized sources. The loops keep the instruction order of the binary
 * (mask / shift / or / store); the variants are not merged even where two look identical.
 */

#include <stdint.h>
#include <string.h>

#include <windows.h>
#include <ddraw.h>

#include "d3d/types.h"

#include "hal/types.h"
#include "hal/convert.h"

#include "gsys/memory.h"

#include "internal/d3d_internal.h"

/* ------------------------------------------------------------------ */
/*  External hooks                                                     */
/* ------------------------------------------------------------------ */

/* When non-zero, the converters invert the alpha they derive (0xFF - a); set through
 * hal_SetInvertAlphaOnConv_57C8D0. */
extern char hal_InvertAlphaOnConv_6D26FC;

/* Expands the low-resolution alpha plane to one byte per source texel; the returned buffer is
 * released by the Blend converters with gsys_free_584960. */
extern uint8_t *__fastcall hal_UpscaleTexture_57C8E0(char *srcPlane,
                                                  uint16_t dstWidth,
                                                  uint16_t dstHeight,
                                                  char scaleExponent,
                                                  char planeFormat);

/* ==================================================================== */
/*  The 25 d3d_Conv* converters (address order)                         */
/*                                                                      */
/*  d3d_ConvIA88_16bpp_580220 and d3d_ConvCI8_16bpp_580DE0 are          */
/*  __userpurge in the binary; here they are __fastcall with explicit   */
/*  parameters (ebx is not an input).                                   */
/* ==================================================================== */

/** @brief Converts an I4 texture plus a separate blend alpha plane to a 16-bit RGB(A) texture. */
uint16_t *__fastcall d3d_ConvI4Blend_16bpp_57CF50(
        uint16_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        int alphaPlaneFormat,
        struct hal_blend_source *blendSource)
{
    uint8_t *alphaCursor;
    uint8_t *alphaPlane;
    uint8_t *srcCursor;
    uint16_t evenWidth;
    uint16_t evenWidthSaved;
    unsigned int pairsLeft;
    int rowsLeft;
    uint8_t rRightShift;
    uint8_t gRightShift;
    uint8_t bRightShift;
    uint8_t aRightShift;
    uint8_t intensityHi;
    uint8_t intensityLo;
    char loNibble;
    (void)dstHeight;

    /* Expand the low-resolution alpha plane to one byte per source texel */
    alphaCursor = (uint8_t *)hal_UpscaleTexture_57C8E0((char *)blendSource->alphaPlane, srcWidth, srcHeight,
                                                       (char)blendSource->scaleExponent, (char)alphaPlaneFormat);
    evenWidth = (uint16_t)((srcWidth + 1) & 0xFFFE);
    alphaPlane = alphaCursor;
    srcCursor = src;
    evenWidthSaved = evenWidth;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            if ( evenWidth )
            {
                rRightShift = (uint8_t)(8 - rBits);
                gRightShift = (uint8_t)(8 - gBits);
                bRightShift = (uint8_t)(8 - bBits);
                aRightShift = (uint8_t)(8 - aBits);
                pairsLeft = ((unsigned int)evenWidth + 1) >> 1;
                do
                {
                    /* First texel: high nibble, alpha from the next plane byte */
                    intensityHi = (uint8_t)((*srcCursor >> 4) | (16 * (*srcCursor >> 4)));
                    dst[0] = (uint16_t)(((intensityHi >> rRightShift) << rShift)
                                        | ((intensityHi >> gRightShift) << gShift)
                                        | ((intensityHi >> bRightShift) << bShift)
                                        | ((alphaCursor[0] >> aRightShift) << aShift));
                    /* Second texel: low nibble */
                    loNibble = (char)(*srcCursor++ & 0xF);
                    intensityLo = (uint8_t)(loNibble | (16 * loNibble));
                    dst[1] = (uint16_t)(((intensityLo >> rRightShift) << rShift)
                                        | ((intensityLo >> gRightShift) << gShift)
                                        | ((intensityLo >> bRightShift) << bShift)
                                        | ((alphaCursor[1] >> aRightShift) << aShift));
                    alphaCursor += 2;
                    dst += 2;
                }
                while ( --pairsLeft );
                evenWidth = evenWidthSaved;
            }
            dst += dstStride - evenWidth;
            --rowsLeft;
        }
        while ( rowsLeft );
    }
    gsys_free_584960(alphaPlane);
    return dst;
}

/** @brief Converts an I4 texture plus a separate blend alpha plane to a 32-bit RGB(A) texture. */
uint32_t *__fastcall d3d_ConvI4Blend_32bpp_57D150(
        uint32_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        int alphaPlaneFormat,
        struct hal_blend_source *blendSource)
{
    uint8_t *alphaPlane;
    uint8_t *alphaCursor;
    uint16_t evenWidth;
    uint16_t evenWidthSaved;
    unsigned int pairsLeft;
    int rowsLeft;
    uint8_t rRightShift;
    uint8_t gRightShift;
    uint8_t bRightShift;
    uint8_t aRightShift;
    uint8_t intensityHi;
    uint8_t intensityLo;
    uint8_t alphaHi;
    uint8_t alphaLo;
    char loNibble;
    (void)dstHeight;

    /* Expand the low-resolution alpha plane to one byte per source texel */
    alphaPlane = (uint8_t *)hal_UpscaleTexture_57C8E0((char *)blendSource->alphaPlane, srcWidth, srcHeight,
                                                      (char)blendSource->scaleExponent, (char)alphaPlaneFormat);
    alphaCursor = alphaPlane;
    evenWidth = (uint16_t)((srcWidth + 1) & 0xFFFE);
    evenWidthSaved = evenWidth;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            if ( evenWidth )
            {
                rRightShift = (uint8_t)(8 - rBits);
                gRightShift = (uint8_t)(8 - gBits);
                bRightShift = (uint8_t)(8 - bBits);
                aRightShift = (uint8_t)(8 - aBits);
                pairsLeft = ((unsigned int)evenWidth + 1) >> 1;
                do
                {
                    alphaHi = *alphaCursor++;
                    intensityHi = (uint8_t)((*src >> 4) | (16 * (*src >> 4)));
                    dst[0] = ((uint32_t)(intensityHi >> rRightShift) << rShift)
                           | ((uint32_t)(intensityHi >> gRightShift) << gShift)
                           | ((uint32_t)(intensityHi >> bRightShift) << bShift)
                           | ((uint32_t)(alphaHi >> aRightShift) << aShift);
                    loNibble = (char)(*src++ & 0xF);
                    alphaLo = *alphaCursor++;
                    intensityLo = (uint8_t)(loNibble | (16 * loNibble));
                    dst[1] = ((uint32_t)(intensityLo >> rRightShift) << rShift)
                           | ((uint32_t)(intensityLo >> gRightShift) << gShift)
                           | ((uint32_t)(intensityLo >> bRightShift) << bShift)
                           | ((uint32_t)(alphaLo >> aRightShift) << aShift);
                    dst += 2;
                }
                while ( --pairsLeft );
                evenWidth = evenWidthSaved;
            }
            dst += dstStride - evenWidth;
            --rowsLeft;
        }
        while ( rowsLeft );
    }
    gsys_free_584960(alphaPlane);
    return dst;
}

/** @brief Converts an I4 texture to a 4-bit-luminance destination (A4L4 8-bit or L4 4-bit texels). */
uint8_t *__fastcall d3d_ConvI4_Lum4_57D390(
        uint8_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t *colorKey,
        uint8_t alphaFlags)
{
    uint16_t evenWidth;
    int rowsLeft;
    unsigned int bytesLeft;
    uint16_t rowsWritten;
    uint16_t rowBytes;
    unsigned int pairsLeft;
    uint8_t alphaByte;
    uint8_t fillByte;
    unsigned int fillDwords;
    uint8_t *lastRow;
    int padRowsLeft;
    char keyNibble;
    char loNibble;

    evenWidth = (uint16_t)((srcWidth + 1) & 0xFFFE);
    if ( colorKey )
    {
        /* A4L4 with colour key: alpha nibble 0xF unless the luminance equals the key nibble */
        keyNibble = (char)(*colorKey >> 4);
        if ( srcHeight )
        {
            rowsLeft = srcHeight;
            do
            {
                if ( evenWidth )
                {
                    pairsLeft = ((unsigned int)evenWidth + 1) >> 1;
                    do
                    {
                        dst[0] = (uint8_t)((*src >> 4) | (keyNibble != (char)(*src >> 4) ? 0xF0 : 0));
                        loNibble = (char)(*src & 0xF);
                        ++src;
                        dst[1] = (uint8_t)(loNibble | (keyNibble != loNibble ? 0xF0 : 0));
                        dst += 2;
                    }
                    while ( --pairsLeft );
                }
                dst += dstStride - evenWidth;
                --rowsLeft;
            }
            while ( rowsLeft );
        }
        return dst;
    }
    if ( (alphaFlags & 4) != 0 )
    {
        /* Alpha = luminance (n | n << 4), with edge clamp */
        rowsWritten = 0;
        if ( srcHeight )
        {
            rowsLeft = srcHeight;
            do
            {
                rowBytes = 0;
                if ( evenWidth )
                {
                    pairsLeft = ((unsigned int)evenWidth + 1) >> 1;
                    rowBytes = (uint16_t)(2 * pairsLeft);
                    do
                    {
                        dst[0] = (uint8_t)((*src >> 4) | (16 * (*src >> 4)));
                        loNibble = (char)(*src++ & 0xF);
                        /* Only the second texel of each pair is inverted (the first is stored unchanged above) */
                        if ( hal_InvertAlphaOnConv_6D26FC )
                            alphaByte = (uint8_t)(-1 - (loNibble | (16 * loNibble)));
                        else
                            alphaByte = (uint8_t)(loNibble | (16 * loNibble));
                        dst[1] = alphaByte;
                        dst += 2;
                    }
                    while ( --pairsLeft );
                }
                if ( rowBytes < dstStride )
                {
                    /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                    fillByte = dst[-1];
                    fillDwords = ((unsigned int)dstStride - rowBytes) >> 2;
                    memset(dst, fillByte, 4 * fillDwords);
                    memset(&dst[4 * fillDwords], fillByte, ((unsigned int)dstStride - rowBytes) & 3);
                    dst += dstStride - rowBytes;
                }
                --rowsLeft;
            }
            while ( rowsLeft );
            rowsWritten = srcHeight;
        }
        lastRow = &dst[-(int)dstStride];
        if ( rowsWritten < dstHeight )
        {
            padRowsLeft = dstHeight - rowsWritten;
            do
            {
                /* Edge clamp: copy the last row until dstHeight rows are written */
                memcpy(dst, lastRow, 4 * (dstStride >> 2));
                memcpy(&dst[4 * (dstStride >> 2)], &lastRow[4 * (dstStride >> 2)], dstStride & 3);
                dst += dstStride;
                --padRowsLeft;
            }
            while ( padRowsLeft );
        }
        return dst;
    }
    /* L4 destination: copy the packed source bytes unchanged, no row padding */
    if ( !srcHeight )
        return dst;
    rowsLeft = srcHeight;
    do
    {
        if ( evenWidth )
        {
            bytesLeft = ((unsigned int)evenWidth + 1) >> 1;
            do
            {
                *dst++ = *src++;
            }
            while ( --bytesLeft );
        }
        --rowsLeft;
    }
    while ( rowsLeft );
    return dst;
}

/** @brief Converts an I8 texture to a 4-bit-luminance destination (A4L4 8-bit or L4 4-bit texels). */
uint8_t *__fastcall d3d_ConvI8_Lum4_57D5C0(
        uint8_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t *colorKey,
        uint8_t alphaFlags)
{
    uint8_t *dstCursor;
    int rowsLeft;
    unsigned int pairsLeft;
    char intensityHi;
    char nibble1;
    char alphaHi;
    char keyNibble;
    char nibble0;
    (void)dstHeight;

    dstCursor = dst;
    if ( colorKey )
    {
        /* A4L4 with colour key; an odd width reads and writes one texel past the row */
        keyNibble = (char)(*colorKey >> 4);
        if ( srcHeight )
        {
            rowsLeft = srcHeight;
            do
            {
                if ( srcWidth )
                {
                    pairsLeft = ((unsigned int)srcWidth + 1) >> 1;
                    do
                    {
                        nibble0 = (char)(src[0] >> 4);
                        dstCursor[0] = (uint8_t)(nibble0 | (keyNibble != nibble0 ? 0xF0 : 0));
                        nibble1 = (char)(src[1] >> 4);
                        dstCursor[1] = (uint8_t)(nibble1 | (nibble1 != keyNibble ? 0xF0 : 0));
                        src += 2;
                        dstCursor += 2;
                    }
                    while ( --pairsLeft );
                }
                dstCursor += dstStride - srcWidth;
                --rowsLeft;
            }
            while ( rowsLeft );
        }
    }
    else if ( (alphaFlags & 4) != 0 )
    {
        /* Alpha = luminance; only the second texel of each pair is inverted */
        if ( srcHeight )
        {
            rowsLeft = srcHeight;
            do
            {
                if ( srcWidth )
                {
                    pairsLeft = ((unsigned int)srcWidth + 1) >> 1;
                    do
                    {
                        intensityHi = (char)(src[0] >> 4);
                        dstCursor[0] = (uint8_t)(intensityHi | (16 * intensityHi));
                        nibble1 = (char)(src[1] >> 4);
                        src += 2;
                        if ( hal_InvertAlphaOnConv_6D26FC )
                            alphaHi = (char)(-1 - 16 * nibble1);
                        else
                            alphaHi = (char)(16 * nibble1);
                        dstCursor[1] = (uint8_t)(nibble1 | alphaHi);
                        dstCursor += 2;
                    }
                    while ( --pairsLeft );
                }
                dstCursor += dstStride - srcWidth;
                --rowsLeft;
            }
            while ( rowsLeft );
        }
    }
    else if ( srcHeight )
    {
        /* L4 destination: one byte per pair, first texel in the low nibble */
        rowsLeft = srcHeight;
        do
        {
            if ( srcWidth )
            {
                pairsLeft = ((unsigned int)srcWidth + 1) >> 1;
                do
                {
                    *dstCursor++ = (uint8_t)((src[1] & 0xF0) | (src[0] >> 4));
                    src += 2;
                }
                while ( --pairsLeft );
            }
            dstCursor += (dstStride - srcWidth) >> 1;
            --rowsLeft;
        }
        while ( rowsLeft );
    }
    return dstCursor;
}

/** @brief Copies a CI4 texture into a DDPF_PALETTEINDEXED4 surface, optionally swapping nibbles. */
uint8_t *__fastcall d3d_ConvCI4_CI4_57D8F0(
        uint8_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t *unusedPalette,
        uint8_t swapNibbles)
{
    uint8_t *dstCursor;
    uint16_t evenWidth;
    int rowsLeft;
    unsigned int bytesLeft;
    uint8_t srcByte;
    (void)dstHeight; (void)unusedPalette;

    dstCursor = dst;
    evenWidth = (uint16_t)((srcWidth + 1) & 0xFFFE);
    if ( swapNibbles )
    {
        /* DirectDraw keeps the first texel in the low nibble */
        if ( srcHeight )
        {
            rowsLeft = srcHeight;
            do
            {
                if ( evenWidth )
                {
                    bytesLeft = ((unsigned int)evenWidth + 1) >> 1;
                    do
                    {
                        srcByte = *src++;
                        *dstCursor++ = (uint8_t)((16 * srcByte) | (srcByte >> 4));
                    }
                    while ( --bytesLeft );
                }
                dstCursor += (dstStride - evenWidth) >> 1;
                --rowsLeft;
            }
            while ( rowsLeft );
        }
    }
    else if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            if ( evenWidth )
            {
                bytesLeft = ((unsigned int)evenWidth + 1) >> 1;
                do
                {
                    *dstCursor++ = *src++;
                }
                while ( --bytesLeft );
            }
            dstCursor += (dstStride - evenWidth) >> 1;
            --rowsLeft;
        }
        while ( rowsLeft );
    }
    return dstCursor;
}

/** @brief Converts an IA88 texture to A4L4 luminance texels. */
uint8_t *__fastcall d3d_ConvIA88_Lum4_57E0B0(
        uint8_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t *unusedColorKey)
{
    uint8_t *dstCursor;
    int texelsLeft;
    char intensity4;
    uint8_t alphaByte;
    int rowsLeft;
    (void)dstHeight; (void)unusedColorKey;

    dstCursor = dst;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            if ( srcWidth )
            {
                texelsLeft = srcWidth;
                do
                {
                    intensity4 = (char)(src[0] >> 4);
                    if ( hal_InvertAlphaOnConv_6D26FC )
                        alphaByte = (uint8_t)(-1 - src[1]);
                    else
                        alphaByte = src[1];
                    src += 2;
                    *dstCursor++ = (uint8_t)(intensity4 | (alphaByte & 0xF0));
                }
                while ( --texelsLeft );
            }
            dstCursor += dstStride - srcWidth;
            --rowsLeft;
        }
        while ( rowsLeft );
    }
    return dstCursor;
}

/** @brief Converts an IA44 texture to 8-bit-luminance A8L8 texels. */
uint8_t *__fastcall d3d_ConvIA44_Lum8_57E140(
        uint8_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t *unusedColorKey)
{
    uint8_t *dstCursor;
    int texelsLeft;
    uint8_t intensity8;
    uint8_t alpha8;
    char alphaNibble;
    int rowsLeft;
    (void)dstHeight; (void)unusedColorKey;

    dstCursor = dst;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            if ( srcWidth )
            {
                texelsLeft = srcWidth;
                do
                {
                    alphaNibble = (char)(*src & 0xF);
                    intensity8 = (uint8_t)((*src >> 4) | (16 * (*src >> 4)));
                    ++src;
                    dstCursor[0] = intensity8;
                    if ( hal_InvertAlphaOnConv_6D26FC )
                        alpha8 = (uint8_t)(-1 - (alphaNibble | (16 * alphaNibble)));
                    else
                        alpha8 = (uint8_t)(alphaNibble | (16 * alphaNibble));
                    dstCursor[1] = alpha8;
                    dstCursor += 2;
                }
                while ( --texelsLeft );
            }
            dstCursor += 2 * (dstStride - srcWidth);
            --rowsLeft;
        }
        while ( rowsLeft );
    }
    return dstCursor;
}

/** @brief Converts an I8 texture plus a blend alpha plane to A4L4 luminance texels. */
uint8_t *__fastcall d3d_ConvI8Blend_Lum4_57E430(
        uint8_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        int alphaPlaneFormat,
        struct hal_blend_source *blendSource)
{
    uint8_t *alphaPlane;
    uint8_t *alphaCursor;
    int texelsLeft;
    char intensity4;
    int rowsLeft;
    (void)dstHeight;

    /* Expand the low-resolution alpha plane to one byte per source texel */
    alphaPlane = (uint8_t *)hal_UpscaleTexture_57C8E0((char *)blendSource->alphaPlane, srcWidth, srcHeight,
                                                      (char)blendSource->scaleExponent, (char)alphaPlaneFormat);
    alphaCursor = alphaPlane;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            if ( srcWidth )
            {
                texelsLeft = srcWidth;
                do
                {
                    intensity4 = (char)(*src++ >> 4);
                    *dst++ = (uint8_t)((*alphaCursor++ & 0xF0) | intensity4);
                }
                while ( --texelsLeft );
            }
            dst += dstStride - srcWidth;
            --rowsLeft;
        }
        while ( rowsLeft );
    }
    gsys_free_584960(alphaPlane);
    return dst;
}

/** @brief Converts an I8 texture plus a blend alpha plane to a 16-bit RGB(A) texture. */
uint16_t *__fastcall d3d_ConvI8Blend_16bpp_57E4D0(
        uint16_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        int alphaPlaneFormat,
        struct hal_blend_source *blendSource)
{
    uint16_t rowsWritten;
    uint16_t texelsWritten;
    uint8_t intensity;
    uint8_t alphaByte;
    unsigned int padTexels;
    uint32_t fillDword;
    unsigned int k;
    uint16_t *padTail;
    int padOdd;
    uint16_t *lastRow;
    uint8_t *alphaCursor;
    int texelsLeft;
    int rowsLeft;
    uint8_t *alphaPlane;
    int padRowsLeft;
    unsigned int rowBytes;

    /* Expand the low-resolution alpha plane to one byte per source texel */
    alphaPlane = (uint8_t *)hal_UpscaleTexture_57C8E0((char *)blendSource->alphaPlane, srcWidth, srcHeight,
                                                      (char)blendSource->scaleExponent, (char)alphaPlaneFormat);
    rowsWritten = 0;
    alphaCursor = alphaPlane;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            texelsWritten = 0;
            if ( srcWidth )
            {
                texelsLeft = srcWidth;
                do
                {
                    intensity = *src++;
                    alphaByte = *alphaCursor++;
                    *dst++ = (uint16_t)(((uint8_t)(intensity >> (8 - rBits)) << rShift)
                                        | ((uint8_t)(intensity >> (8 - gBits)) << gShift)
                                        | ((uint8_t)(intensity >> (8 - bBits)) << bShift)
                                        | ((uint8_t)(alphaByte >> (8 - aBits)) << aShift));
                }
                while ( --texelsLeft );
                texelsWritten = srcWidth;
            }
            if ( texelsWritten < dstStride )
            {
                /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                padTexels = (unsigned int)dstStride - texelsWritten;
                fillDword = ((uint32_t)dst[-1] << 16) | dst[-1];
                for ( k = 0; k < (padTexels >> 1); ++k )
                    ((uint32_t *)dst)[k] = fillDword;
                padTail = &dst[2 * (padTexels >> 1)];
                for ( padOdd = padTexels & 1; padOdd; --padOdd )
                    *padTail++ = (uint16_t)fillDword;
                dst += padTexels;
            }
            --rowsLeft;
        }
        while ( rowsLeft );
        rowsWritten = srcHeight;
    }
    lastRow = &dst[-(int)dstStride];
    if ( rowsWritten < dstHeight )
    {
        rowBytes = 2u * dstStride;
        padRowsLeft = dstHeight - rowsWritten;
        do
        {
            /* Edge clamp: copy the last row until dstHeight rows are written */
            memcpy(dst, lastRow, 4 * (rowBytes >> 2));
            memcpy(&dst[2 * (rowBytes >> 2)], &lastRow[2 * (rowBytes >> 2)], rowBytes & 3);
            dst += dstStride;
            --padRowsLeft;
        }
        while ( padRowsLeft );
    }
    gsys_free_584960(alphaPlane);
    return dst;
}

/** @brief Converts an I8 texture plus a blend alpha plane to a 32-bit RGB(A) texture. */
uint32_t *__fastcall d3d_ConvI8Blend_32bpp_57E6F0(
        uint32_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        int alphaPlaneFormat,
        struct hal_blend_source *blendSource)
{
    uint16_t rowsWritten;
    uint16_t texelsWritten;
    uint8_t intensity;
    uint8_t alphaByte;
    uint32_t fillTexel;
    unsigned int k;
    uint32_t *lastRow;
    uint8_t *alphaPlane;
    uint8_t *alphaCursor;
    int rowsLeft;
    int texelsLeft;
    int padRowsLeft;

    /* Expand the low-resolution alpha plane to one byte per source texel */
    alphaPlane = (uint8_t *)hal_UpscaleTexture_57C8E0((char *)blendSource->alphaPlane, srcWidth, srcHeight,
                                                      (char)blendSource->scaleExponent, (char)alphaPlaneFormat);
    rowsWritten = 0;
    alphaCursor = alphaPlane;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            texelsWritten = 0;
            if ( srcWidth )
            {
                texelsLeft = srcWidth;
                do
                {
                    intensity = *src++;
                    alphaByte = *alphaCursor++;
                    *dst++ = ((uint32_t)(intensity >> (8 - rBits)) << rShift)
                           | ((uint32_t)(intensity >> (8 - gBits)) << gShift)
                           | ((uint32_t)(intensity >> (8 - bBits)) << bShift)
                           | ((uint32_t)(alphaByte >> (8 - aBits)) << aShift);
                }
                while ( --texelsLeft );
                texelsWritten = srcWidth;
            }
            if ( texelsWritten < dstStride )
            {
                /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                fillTexel = dst[-1];
                for ( k = 0; k < (unsigned int)(dstStride - texelsWritten); ++k )
                    dst[k] = fillTexel;
                dst += dstStride - texelsWritten;
            }
            --rowsLeft;
        }
        while ( rowsLeft );
        rowsWritten = srcHeight;
    }
    lastRow = &dst[-(int)dstStride];
    if ( rowsWritten < dstHeight )
    {
        padRowsLeft = dstHeight - rowsWritten;
        do
        {
            /* Edge clamp: copy the last row until dstHeight rows are written */
            memcpy(dst, lastRow, 4u * dstStride);
            dst += dstStride;
            --padRowsLeft;
        }
        while ( padRowsLeft );
    }
    gsys_free_584960(alphaPlane);
    return dst;
}

/** @brief Converts an ARGB1555 texture to a 32-bit RGB(A) texture. */
uint32_t *__fastcall d3d_ConvARGB1555_32bpp_57ECA0(
        uint32_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint16_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        uint8_t *colorKey,
        int alphaPlaneFormat,
        struct hal_blend_source *blendSource)
{
    uint16_t srcWord;
    uint16_t rowsWritten;
    uint16_t texelsWritten;
    uint8_t red8;
    uint8_t green8;
    uint8_t blue8;
    uint8_t alphaRaw;
    uint8_t alpha8;
    unsigned int padTexels;
    uint32_t fillTexel;
    unsigned int k;
    uint32_t *lastRow;
    int rowsLeft;
    int useAlphaPlane;
    uint8_t *alphaPlane = NULL;
    uint8_t *alphaCursor = NULL;
    int padRowsLeft;
    int texelsLeft;
    (void)dstHeight;

    useAlphaPlane = alphaPlaneFormat & 3;
    if ( (alphaPlaneFormat & 3) != 0 )
    {
        /* Expand the low-resolution alpha plane to one byte per source texel; the binary reuses
         * the alphaPlaneFormat argument slot as the plane cursor */
        alphaPlane = (uint8_t *)hal_UpscaleTexture_57C8E0((char *)blendSource->alphaPlane, srcWidth, srcHeight,
                                                          (char)blendSource->scaleExponent,
                                                          (char)alphaPlaneFormat);
        alphaCursor = alphaPlane;
    }
    rowsWritten = 0;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            texelsWritten = 0;
            if ( srcWidth )
            {
                texelsLeft = srcWidth;
                do
                {
                    srcWord = *src++;
                    red8 = (uint8_t)((8 * ((srcWord >> 10) & 0x1F)) | (((srcWord >> 10) & 0x1F) >> 2));
                    green8 = (uint8_t)((8 * ((srcWord >> 5) & 0x1F)) | (((srcWord >> 5) & 0x1F) >> 2));
                    blue8 = (uint8_t)((8 * (srcWord & 0x1F)) | ((srcWord & 0x1F) >> 2));
                    if ( colorKey )
                    {
                        /* Colour-keyed alpha is not inverted */
                        alpha8 = (red8 == colorKey[0] && green8 == colorKey[1] && blue8 == colorKey[2]) ? 0 : 0xFF;
                    }
                    else
                    {
                        if ( useAlphaPlane )
                            alphaRaw = *alphaCursor++;
                        else
                            alphaRaw = (uint8_t)-((srcWord & 0x8000) != 0);
                        alpha8 = alphaRaw;
                        if ( hal_InvertAlphaOnConv_6D26FC )
                            alpha8 = (uint8_t)(-1 - alphaRaw);
                    }
                    *dst++ = ((uint32_t)(red8 >> (8 - rBits)) << rShift)
                           | ((uint32_t)(green8 >> (8 - gBits)) << gShift)
                           | ((uint32_t)(blue8 >> (8 - bBits)) << bShift)
                           | ((uint32_t)(alpha8 >> (8 - aBits)) << aShift);
                }
                while ( --texelsLeft );
                texelsWritten = srcWidth;
            }
            if ( texelsWritten < dstStride )
            {
                /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                padTexels = (unsigned int)dstStride - texelsWritten;
                fillTexel = dst[-1];
                for ( k = 0; k < padTexels; ++k )
                    dst[k] = fillTexel;
                dst += padTexels;
            }
            --rowsLeft;
        }
        while ( rowsLeft );
        rowsWritten = srcHeight;
    }
    lastRow = &dst[-(int)dstStride];
    if ( rowsWritten < dstHeight )
    {
        padRowsLeft = dstHeight - rowsWritten;
        do
        {
            /* Edge clamp: copy the last row until dstHeight rows are written */
            memcpy(dst, lastRow, 4u * dstStride);
            dst += dstStride;
            --padRowsLeft;
        }
        while ( padRowsLeft );
    }
    if ( useAlphaPlane )
        gsys_free_584960(alphaPlane);
    return dst;
}

/* Guard: a texture that is larger than its picture keeps what was in its memory in the original. The two converters below
   fill it with the last texel of each row and the last row, as the others do. */

static uint32_t *d3d_FillRow(uint32_t *dst, int count)
{
    for (int i = 0; i < count; ++i)
    {
        dst[i] = dst[-1];
    }

    return dst + count;
}

static uint32_t *d3d_RepeatLastRow(uint32_t *dst, int stride, int rows)
{
    for (int i = 0; i < rows; ++i)
    {
        memcpy(dst, dst - stride, (size_t)stride * sizeof(*dst));
        dst += stride;
    }

    return dst;
}

/** @brief Converts an RGB24 texture (3 bytes R, G, B per texel) to a 32-bit RGB(A) texture. */
uint32_t *__fastcall d3d_ConvRGB24_32bpp_57F260(
        uint32_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        uint8_t *colorKey)
{
    int texelsLeft;
    int rowsLeft;
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    uint8_t alpha;

    if (!srcWidth || !srcHeight)
    {
        return dst;
    }
    rowsLeft = srcHeight;
    do
    {
        if ( srcWidth )
        {
            texelsLeft = srcWidth;
            do
            {
                red = src[0];
                green = src[1];
                blue = src[2];
                src += 3;
                if ( colorKey )
                    alpha = (red == colorKey[0] && green == colorKey[1] && blue == colorKey[2]) ? 0 : 0xFF;
                else
                    alpha = hal_InvertAlphaOnConv_6D26FC != 0 ? 0 : 0xFF;
                *dst++ = ((uint32_t)(blue >> (8 - bBits)) << bShift)
                       | ((uint32_t)(alpha >> (8 - aBits)) << aShift)
                       | ((uint32_t)(red >> (8 - rBits)) << rShift)
                       | ((uint32_t)(green >> (8 - gBits)) << gShift);
            }
            while ( --texelsLeft );
        }
        dst = d3d_FillRow(dst, dstStride - srcWidth);
        --rowsLeft;
    }
    while ( rowsLeft );
    return d3d_RepeatLastRow(dst, dstStride, dstHeight - srcHeight);
}

/** @brief Converts an RGBA32 texture (4 bytes R, G, B, A per texel) to a 32-bit RGB(A) texture. */
uint32_t *__fastcall d3d_ConvRGBA32_32bpp_57F5A0(
        uint32_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        uint8_t *unusedColorKey)
{
    int texelsLeft;
    int rowsLeft;
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    uint8_t alpha;
    (void)unusedColorKey;

    if (!srcWidth || !srcHeight)
    {
        return dst;
    }
    rowsLeft = srcHeight;
    do
    {
        if ( srcWidth )
        {
            texelsLeft = srcWidth;
            do
            {
                red = src[0];
                green = src[1];
                blue = src[2];
                alpha = hal_InvertAlphaOnConv_6D26FC ? (uint8_t)(-1 - src[3]) : src[3];
                src += 4;
                *dst++ = ((uint32_t)(alpha >> (8 - aBits)) << aShift)
                       | ((uint32_t)(red >> (8 - rBits)) << rShift)
                       | ((uint32_t)(green >> (8 - gBits)) << gShift)
                       | ((uint32_t)(blue >> (8 - bBits)) << bShift);
            }
            while ( --texelsLeft );
        }
        dst = d3d_FillRow(dst, dstStride - srcWidth);
        --rowsLeft;
    }
    while ( rowsLeft );
    return d3d_RepeatLastRow(dst, dstStride, dstHeight - srcHeight);
}

/** @brief Converts an I4 texture to a 16-bit RGB(A) texture (alpha from intensity or colour key). */
uint16_t *__fastcall d3d_ConvI4_16bpp_57F740(
        uint16_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        uint8_t *colorKey,
        int unusedAlphaFlags)
{
    uint16_t evenWidth;
    uint16_t rowsWritten;
    uint16_t column;
    char nibble;
    uint8_t intensity8;
    uint8_t alpha8;
    unsigned int padTexels;
    uint32_t fillDword;
    unsigned int k;
    uint16_t *padTail;
    int padOdd;
    unsigned int rowBytes;
    uint16_t *lastRow;
    int rowsLeft;
    int padRowsLeft;
    (void)unusedAlphaFlags;

    evenWidth = (uint16_t)((srcWidth + 1) & 0xFFFE);
    rowsWritten = 0;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            column = 0;
            if ( evenWidth )
            {
                do
                {
                    /* Even column: high nibble; odd column: low nibble, then advance src */
                    if ( (column & 1) != 0 )
                        nibble = (char)(*src++ & 0xF);
                    else
                        nibble = (char)(*src >> 4);
                    intensity8 = (uint8_t)(nibble | (16 * nibble));
                    if ( colorKey )
                        alpha8 = (intensity8 == colorKey[0] && intensity8 == colorKey[1] && intensity8 == colorKey[2])
                               ? 0 : 0xFF;
                    else
                        alpha8 = hal_InvertAlphaOnConv_6D26FC ? (uint8_t)(-1 - intensity8) : intensity8;
                    *dst++ = (uint16_t)(((uint8_t)(intensity8 >> (8 - rBits)) << rShift)
                                        | ((uint8_t)(intensity8 >> (8 - gBits)) << gShift)
                                        | ((uint8_t)(intensity8 >> (8 - bBits)) << bShift)
                                        | ((uint8_t)(alpha8 >> (8 - aBits)) << aShift));
                    ++column;
                }
                while ( column < evenWidth );
            }
            if ( column < dstStride )
            {
                /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                padTexels = (unsigned int)dstStride - column;
                fillDword = ((uint32_t)dst[-1] << 16) | dst[-1];
                for ( k = 0; k < (padTexels >> 1); ++k )
                    ((uint32_t *)dst)[k] = fillDword;
                padTail = &dst[2 * (padTexels >> 1)];
                for ( padOdd = padTexels & 1; padOdd; --padOdd )
                    *padTail++ = (uint16_t)fillDword;
                dst += padTexels;
            }
            --rowsLeft;
        }
        while ( rowsLeft );
        rowsWritten = srcHeight;
    }
    rowBytes = 2u * dstStride;
    lastRow = &dst[-(int)dstStride];
    if ( rowsWritten < dstHeight )
    {
        padRowsLeft = dstHeight - rowsWritten;
        do
        {
            /* Edge clamp: copy the last row until dstHeight rows are written */
            memcpy(dst, lastRow, 4 * (rowBytes >> 2));
            memcpy(&dst[2 * (rowBytes >> 2)], &lastRow[2 * (rowBytes >> 2)], rowBytes & 3);
            dst += dstStride;
            --padRowsLeft;
        }
        while ( padRowsLeft );
    }
    return dst;
}

/** @brief Converts an I8 texture to a 16-bit RGB(A) texture (alpha from intensity or colour key). */
uint16_t *__fastcall d3d_ConvI8_16bpp_57F960(
        uint16_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        uint8_t *colorKey,
        int unusedAlphaFlags)
{
    uint16_t rowsWritten;
    uint16_t texelsWritten;
    uint8_t intensity;
    uint8_t alpha8;
    unsigned int padTexels;
    uint32_t fillDword;
    unsigned int k;
    uint16_t *padTail;
    int padOdd;
    uint16_t *lastRow;
    int texelsLeft;
    int rowsLeft;
    int padRowsLeft;
    unsigned int rowBytes;
    (void)unusedAlphaFlags;

    rowsWritten = 0;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            texelsWritten = 0;
            if ( srcWidth )
            {
                texelsLeft = srcWidth;
                do
                {
                    intensity = *src++;
                    if ( colorKey )
                        alpha8 = (intensity == colorKey[0] && intensity == colorKey[1] && intensity == colorKey[2])
                               ? 0 : 0xFF;
                    else
                        alpha8 = hal_InvertAlphaOnConv_6D26FC ? (uint8_t)(-1 - intensity) : intensity;
                    *dst++ = (uint16_t)(((uint8_t)(intensity >> (8 - rBits)) << rShift)
                                        | ((uint8_t)(intensity >> (8 - gBits)) << gShift)
                                        | ((uint8_t)(intensity >> (8 - bBits)) << bShift)
                                        | ((uint8_t)(alpha8 >> (8 - aBits)) << aShift));
                }
                while ( --texelsLeft );
                texelsWritten = srcWidth;
            }
            if ( texelsWritten < dstStride )
            {
                /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                padTexels = (unsigned int)dstStride - texelsWritten;
                fillDword = ((uint32_t)dst[-1] << 16) | dst[-1];
                for ( k = 0; k < (padTexels >> 1); ++k )
                    ((uint32_t *)dst)[k] = fillDword;
                padTail = &dst[2 * (padTexels >> 1)];
                for ( padOdd = padTexels & 1; padOdd; --padOdd )
                    *padTail++ = (uint16_t)fillDword;
                dst += padTexels;
            }
            --rowsLeft;
        }
        while ( rowsLeft );
        rowsWritten = srcHeight;
    }
    lastRow = &dst[-(int)dstStride];
    if ( rowsWritten < dstHeight )
    {
        rowBytes = 2u * dstStride;
        padRowsLeft = dstHeight - rowsWritten;
        do
        {
            /* Edge clamp: copy the last row until dstHeight rows are written */
            memcpy(dst, lastRow, 4 * (rowBytes >> 2));
            memcpy(&dst[2 * (rowBytes >> 2)], &lastRow[2 * (rowBytes >> 2)], rowBytes & 3);
            dst += dstStride;
            --padRowsLeft;
        }
        while ( padRowsLeft );
    }
    return dst;
}

/** @brief Converts an I4 texture to a 32-bit RGB(A) texture (alpha from intensity or colour key). */
uint32_t *__fastcall d3d_ConvI4_32bpp_57FB70(
        uint32_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        uint8_t *colorKey,
        int unusedAlphaFlags)
{
    uint16_t evenWidth;
    uint16_t rowsWritten;
    uint16_t column;
    char nibble;
    uint8_t intensity8;
    uint8_t alpha8;
    uint32_t lastTexel;
    unsigned int padTexels;
    unsigned int k;
    uint32_t *lastRow;
    int rowsLeft;
    int padRowsLeft;
    (void)unusedAlphaFlags;

    evenWidth = (uint16_t)((srcWidth + 1) & 0xFFFE);
    rowsWritten = 0;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            column = 0;
            if ( evenWidth )
            {
                do
                {
                    /* Even column: high nibble; odd column: low nibble, then advance src */
                    if ( (column & 1) != 0 )
                        nibble = (char)(*src++ & 0xF);
                    else
                        nibble = (char)(*src >> 4);
                    intensity8 = (uint8_t)(nibble | (16 * nibble));
                    if ( colorKey )
                        alpha8 = (intensity8 == colorKey[0] && intensity8 == colorKey[1] && intensity8 == colorKey[2])
                               ? 0 : 0xFF;
                    else
                        alpha8 = hal_InvertAlphaOnConv_6D26FC ? (uint8_t)(-1 - intensity8) : intensity8;
                    *dst++ = ((uint32_t)(intensity8 >> (8 - rBits)) << rShift)
                           | ((uint32_t)(intensity8 >> (8 - gBits)) << gShift)
                           | ((uint32_t)(intensity8 >> (8 - bBits)) << bShift)
                           | ((uint32_t)(alpha8 >> (8 - aBits)) << aShift);
                    ++column;
                }
                while ( column < evenWidth );
            }
            /* The last texel is read for every row, also when no padding follows */
            lastTexel = dst[-1];
            if ( column < dstStride )
            {
                /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                padTexels = (unsigned int)dstStride - column;
                for ( k = 0; k < padTexels; ++k )
                    dst[k] = lastTexel;
                dst += padTexels;
            }
            --rowsLeft;
        }
        while ( rowsLeft );
        rowsWritten = srcHeight;
    }
    lastRow = &dst[-(int)dstStride];
    if ( rowsWritten < dstHeight )
    {
        padRowsLeft = dstHeight - rowsWritten;
        do
        {
            /* Edge clamp: copy the last row until dstHeight rows are written */
            memcpy(dst, lastRow, 4u * dstStride);
            dst += dstStride;
            --padRowsLeft;
        }
        while ( padRowsLeft );
    }
    return dst;
}

/** @brief Converts an I8 texture to a 32-bit RGB(A) texture (alpha from intensity or colour key). */
uint32_t *__fastcall d3d_ConvI8_32bpp_57FDB0(
        uint32_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        uint8_t *colorKey,
        int unusedAlphaFlags)
{
    uint16_t rowsWritten;
    uint16_t texelsWritten;
    uint8_t intensity;
    uint8_t alpha8;
    uint32_t fillTexel;
    unsigned int k;
    uint32_t *lastRow;
    int rowsLeft;
    int texelsLeft;
    int padRowsLeft;
    (void)unusedAlphaFlags;

    rowsWritten = 0;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            texelsWritten = 0;
            if ( srcWidth )
            {
                texelsLeft = srcWidth;
                do
                {
                    intensity = *src++;
                    if ( colorKey )
                        alpha8 = (intensity == colorKey[0] && intensity == colorKey[1] && intensity == colorKey[2])
                               ? 0 : 0xFF;
                    else
                        alpha8 = hal_InvertAlphaOnConv_6D26FC ? (uint8_t)(-1 - intensity) : intensity;
                    *dst++ = ((uint32_t)(intensity >> (8 - rBits)) << rShift)
                           | ((uint32_t)(intensity >> (8 - gBits)) << gShift)
                           | ((uint32_t)(intensity >> (8 - bBits)) << bShift)
                           | ((uint32_t)(alpha8 >> (8 - aBits)) << aShift);
                }
                while ( --texelsLeft );
                texelsWritten = srcWidth;
            }
            if ( texelsWritten < dstStride )
            {
                /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                fillTexel = dst[-1];
                for ( k = 0; k < (unsigned int)(dstStride - texelsWritten); ++k )
                    dst[k] = fillTexel;
                dst += dstStride - texelsWritten;
            }
            --rowsLeft;
        }
        while ( rowsLeft );
        rowsWritten = srcHeight;
    }
    lastRow = &dst[-(int)dstStride];
    if ( rowsWritten < dstHeight )
    {
        padRowsLeft = dstHeight - rowsWritten;
        do
        {
            /* Edge clamp: copy the last row until dstHeight rows are written */
            memcpy(dst, lastRow, 4u * dstStride);
            dst += dstStride;
            --padRowsLeft;
        }
        while ( padRowsLeft );
    }
    return dst;
}

/** @brief Converts an IA44 texture to a 16-bit RGB(A) texture. */
uint16_t *__fastcall d3d_ConvIA44_16bpp_57FFD0(
        uint16_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        uint8_t *colorKey)
{
    uint16_t rowsWritten;
    uint16_t texelsWritten;
    uint8_t intensity8;
    uint8_t alpha8;
    char alphaNibble;
    unsigned int padTexels;
    uint32_t fillDword;
    unsigned int k;
    uint16_t *padTail;
    int padOdd;
    uint16_t *lastRow;
    int texelsLeft;
    int rowsLeft;
    int padRowsLeft;
    unsigned int rowBytes;

    rowsWritten = 0;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            texelsWritten = 0;
            if ( srcWidth )
            {
                texelsLeft = srcWidth;
                do
                {
                    alphaNibble = (char)(*src & 0xF);
                    intensity8 = (uint8_t)((*src >> 4) | (16 * (*src >> 4)));
                    if ( colorKey )
                        alpha8 = (intensity8 == colorKey[0] && intensity8 == colorKey[1] && intensity8 == colorKey[2])
                               ? 0 : 0xFF;
                    else
                        alpha8 = hal_InvertAlphaOnConv_6D26FC
                               ? (uint8_t)(-1 - (alphaNibble | (16 * alphaNibble)))
                               : (uint8_t)(alphaNibble | (16 * alphaNibble));
                    ++src;
                    *dst++ = (uint16_t)(((uint8_t)(intensity8 >> (8 - rBits)) << rShift)
                                        | ((uint8_t)(intensity8 >> (8 - gBits)) << gShift)
                                        | ((uint8_t)(intensity8 >> (8 - bBits)) << bShift)
                                        | ((uint8_t)(alpha8 >> (8 - aBits)) << aShift));
                }
                while ( --texelsLeft );
                texelsWritten = srcWidth;
            }
            if ( texelsWritten < dstStride )
            {
                /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                padTexels = (unsigned int)dstStride - texelsWritten;
                fillDword = ((uint32_t)dst[-1] << 16) | dst[-1];
                for ( k = 0; k < (padTexels >> 1); ++k )
                    ((uint32_t *)dst)[k] = fillDword;
                padTail = &dst[2 * (padTexels >> 1)];
                for ( padOdd = padTexels & 1; padOdd; --padOdd )
                    *padTail++ = (uint16_t)fillDword;
                dst += padTexels;
            }
            --rowsLeft;
        }
        while ( rowsLeft );
        rowsWritten = srcHeight;
    }
    lastRow = &dst[-(int)dstStride];
    if ( rowsWritten < dstHeight )
    {
        rowBytes = 2u * dstStride;
        padRowsLeft = dstHeight - rowsWritten;
        do
        {
            /* Edge clamp: copy the last row until dstHeight rows are written */
            memcpy(dst, lastRow, 4 * (rowBytes >> 2));
            memcpy(&dst[2 * (rowBytes >> 2)], &lastRow[2 * (rowBytes >> 2)], rowBytes & 3);
            dst += dstStride;
            --padRowsLeft;
        }
        while ( padRowsLeft );
    }
    return dst;
}

/** @brief Converts an IA88 texture to a 16-bit RGB(A) texture. */
uint16_t *__fastcall d3d_ConvIA88_16bpp_580220(
        uint16_t *dst,
        int dstStride,
        uint32_t ebxScratch, /* ebx is not an input */
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        uint8_t *colorKey)
{
    uint16_t strideSaved;
    uint16_t rowsWritten;
    uint16_t texelsWritten;
    uint8_t intensity;
    uint8_t alphaScratch;
    unsigned int padTexels;
    uint32_t fillDword;
    unsigned int k;
    uint16_t *padTail;
    unsigned int padOdd;
    uint16_t *lastRow;
    int texelsLeft;
    int rowsLeft;
    int padRowsLeft;
    unsigned int rowBytes;
    (void)ebxScratch; /* ebx is not an input: alphaScratch below plays its role */

    rowsWritten = 0;
    strideSaved = (uint16_t)dstStride;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            texelsWritten = 0;
            if ( srcWidth )
            {
                texelsLeft = srcWidth;
                do
                {
                    intensity = src[0];
                    if ( hal_InvertAlphaOnConv_6D26FC )
                        alphaScratch = (uint8_t)(-1 - src[1]);
                    else
                        alphaScratch = src[1];
                    src += 2;
                    /* The colour key overrides the (possibly inverted) alpha */
                    if ( colorKey )
                    {
                        if ( intensity == colorKey[0] && intensity == colorKey[1] && intensity == colorKey[2] )
                            alphaScratch = 0;
                        else
                            alphaScratch = 0xFF;
                    }
                    *dst++ = (uint16_t)(((uint8_t)(intensity >> (8 - rBits)) << rShift)
                                        | ((uint8_t)(intensity >> (8 - gBits)) << gShift)
                                        | ((uint8_t)(intensity >> (8 - bBits)) << bShift)
                                        | ((uint8_t)(alphaScratch >> (8 - aBits)) << aShift));
                }
                while ( --texelsLeft );
                texelsWritten = srcWidth;
            }
            if ( texelsWritten < strideSaved )
            {
                /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                padTexels = (unsigned int)strideSaved - texelsWritten;
                fillDword = ((uint32_t)dst[-1] << 16) | dst[-1];
                for ( k = 0; k < (padTexels >> 1); ++k )
                    ((uint32_t *)dst)[k] = fillDword;
                padTail = &dst[2 * (padTexels >> 1)];
                for ( padOdd = padTexels & 1; padOdd; --padOdd )
                    *padTail++ = (uint16_t)fillDword;
                dst += padTexels;
            }
            --rowsLeft;
        }
        while ( rowsLeft );
        rowsWritten = srcHeight;
    }
    lastRow = &dst[-(int)strideSaved];
    if ( rowsWritten < dstHeight )
    {
        rowBytes = 2u * strideSaved;
        padRowsLeft = dstHeight - rowsWritten;
        do
        {
            /* Edge clamp: copy the last row until dstHeight rows are written */
            memcpy(dst, lastRow, 4 * (rowBytes >> 2));
            memcpy(&dst[2 * (rowBytes >> 2)], &lastRow[2 * (rowBytes >> 2)], rowBytes & 3);
            dst += strideSaved;
            --padRowsLeft;
        }
        while ( padRowsLeft );
    }
    return dst;
}

/** @brief Converts an IA44 texture to a 32-bit RGB(A) texture. */
uint32_t *__fastcall d3d_ConvIA44_32bpp_580430(
        uint32_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        uint8_t *colorKey)
{
    uint16_t rowsWritten;
    uint16_t texelsWritten;
    uint8_t intensity8;
    uint8_t alpha8;
    char alphaNibble;
    uint32_t fillTexel;
    unsigned int k;
    uint32_t *lastRow;
    int rowsLeft;
    int texelsLeft;
    int padRowsLeft;

    rowsWritten = 0;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            texelsWritten = 0;
            if ( srcWidth )
            {
                texelsLeft = srcWidth;
                do
                {
                    intensity8 = (uint8_t)((*src >> 4) | (16 * (*src >> 4)));
                    alphaNibble = (char)(*src & 0xF);
                    if ( colorKey )
                        alpha8 = (intensity8 == colorKey[0] && intensity8 == colorKey[1] && intensity8 == colorKey[2])
                               ? 0 : 0xFF;
                    else
                        alpha8 = hal_InvertAlphaOnConv_6D26FC
                               ? (uint8_t)(-1 - (alphaNibble | (16 * alphaNibble)))
                               : (uint8_t)(alphaNibble | (16 * alphaNibble));
                    ++src;
                    *dst++ = ((uint32_t)(intensity8 >> (8 - rBits)) << rShift)
                           | ((uint32_t)(intensity8 >> (8 - gBits)) << gShift)
                           | ((uint32_t)(intensity8 >> (8 - bBits)) << bShift)
                           | ((uint32_t)(alpha8 >> (8 - aBits)) << aShift);
                }
                while ( --texelsLeft );
                texelsWritten = srcWidth;
            }
            if ( texelsWritten < dstStride )
            {
                /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                fillTexel = dst[-1];
                for ( k = 0; k < (unsigned int)(dstStride - texelsWritten); ++k )
                    dst[k] = fillTexel;
                dst += dstStride - texelsWritten;
            }
            --rowsLeft;
        }
        while ( rowsLeft );
        rowsWritten = srcHeight;
    }
    lastRow = &dst[-(int)dstStride];
    if ( rowsWritten < dstHeight )
    {
        padRowsLeft = dstHeight - rowsWritten;
        do
        {
            /* Edge clamp: copy the last row until dstHeight rows are written */
            memcpy(dst, lastRow, 4u * dstStride);
            dst += dstStride;
            --padRowsLeft;
        }
        while ( padRowsLeft );
    }
    return dst;
}

/** @brief Converts an IA88 texture to a 32-bit RGB(A) texture. */
uint32_t *__fastcall d3d_ConvIA88_32bpp_580680(
        uint32_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        uint8_t *colorKey)
{
    uint16_t rowsWritten;
    uint16_t texelsWritten;
    uint8_t intensity;
    uint8_t alpha8;
    uint32_t fillTexel;
    unsigned int k;
    uint32_t *lastRow;
    int rowsLeft;
    int texelsLeft;
    int padRowsLeft;

    rowsWritten = 0;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            texelsWritten = 0;
            if ( srcWidth )
            {
                texelsLeft = srcWidth;
                do
                {
                    intensity = src[0];
                    if ( hal_InvertAlphaOnConv_6D26FC )
                        alpha8 = (uint8_t)(-1 - src[1]);
                    else
                        alpha8 = src[1];
                    src += 2;
                    /* The colour key overrides the (possibly inverted) alpha */
                    if ( colorKey )
                        alpha8 = (intensity == colorKey[0] && intensity == colorKey[1] && intensity == colorKey[2])
                               ? 0 : 0xFF;
                    *dst++ = ((uint32_t)(intensity >> (8 - rBits)) << rShift)
                           | ((uint32_t)(intensity >> (8 - gBits)) << gShift)
                           | ((uint32_t)(intensity >> (8 - bBits)) << bShift)
                           | ((uint32_t)(alpha8 >> (8 - aBits)) << aShift);
                }
                while ( --texelsLeft );
                texelsWritten = srcWidth;
            }
            if ( texelsWritten < dstStride )
            {
                /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                fillTexel = dst[-1];
                for ( k = 0; k < (unsigned int)(dstStride - texelsWritten); ++k )
                    dst[k] = fillTexel;
                dst += dstStride - texelsWritten;
            }
            --rowsLeft;
        }
        while ( rowsLeft );
        rowsWritten = srcHeight;
    }
    lastRow = &dst[-(int)dstStride];
    if ( rowsWritten < dstHeight )
    {
        padRowsLeft = dstHeight - rowsWritten;
        do
        {
            /* Edge clamp: copy the last row until dstHeight rows are written */
            memcpy(dst, lastRow, 4u * dstStride);
            dst += dstStride;
            --padRowsLeft;
        }
        while ( padRowsLeft );
    }
    return dst;
}

/** @brief Converts a CI4 texture to a 16-bit RGB(A) texture through the palette. */
uint16_t *__fastcall d3d_ConvCI4_16bpp_5808A0(
        uint16_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        uint8_t *palette,
        uint8_t *colorKey,
        uint8_t paletteHasAlpha)
{
    uint16_t rowsWritten;
    uint16_t evenWidth;
    uint16_t column;
    char index;
    uint8_t *entry;
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    uint8_t alpha;
    unsigned int padTexels;
    uint32_t fillDword;
    unsigned int k;
    uint16_t *padTail;
    int padOdd;
    uint16_t *lastRow;
    int rowsLeft;
    int padRowsLeft;
    unsigned int rowBytes;

    rowsWritten = 0;
    evenWidth = (uint16_t)((srcWidth + 1) & 0xFFFE);
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            column = 0;
            if ( evenWidth )
            {
                do
                {
                    /* Even column: high nibble; odd column: low nibble, then advance src */
                    if ( (column & 1) != 0 )
                        index = (char)(*src++ & 0xF);
                    else
                        index = (char)(*src >> 4);
                    if ( paletteHasAlpha )
                    {
                        /* 4-byte RGBA entries */
                        entry = &palette[(uint8_t)(4 * index)];
                        red = entry[0];
                        green = entry[1];
                        blue = entry[2];
                        if ( hal_InvertAlphaOnConv_6D26FC )
                            alpha = (uint8_t)(-1 - entry[3]);
                        else
                            alpha = entry[3];
                    }
                    else
                    {
                        /* 3-byte RGB entries */
                        entry = &palette[(uint8_t)(3 * index)];
                        red = entry[0];
                        blue = entry[2];
                        green = entry[1];
                        alpha = hal_InvertAlphaOnConv_6D26FC != 0 ? 0 : 0xFF;
                    }
                    /* The colour key overrides the palette alpha */
                    if ( colorKey )
                    {
                        if ( red == colorKey[0] && green == colorKey[1] && blue == colorKey[2] )
                            alpha = 0;
                        else
                            alpha = 0xFF;
                    }
                    *dst++ = (uint16_t)(((uint8_t)(red >> (8 - rBits)) << rShift)
                                        | ((uint8_t)(green >> (8 - gBits)) << gShift)
                                        | ((uint8_t)(blue >> (8 - bBits)) << bShift)
                                        | ((uint8_t)(alpha >> (8 - aBits)) << aShift));
                    ++column;
                }
                while ( column < evenWidth );
            }
            if ( column < dstStride )
            {
                /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                padTexels = (unsigned int)dstStride - column;
                fillDword = ((uint32_t)dst[-1] << 16) | dst[-1];
                for ( k = 0; k < (padTexels >> 1); ++k )
                    ((uint32_t *)dst)[k] = fillDword;
                padTail = &dst[2 * (padTexels >> 1)];
                for ( padOdd = padTexels & 1; padOdd; --padOdd )
                    *padTail++ = (uint16_t)fillDword;
                dst += padTexels;
            }
            --rowsLeft;
        }
        while ( rowsLeft );
        rowsWritten = srcHeight;
    }
    lastRow = &dst[-(int)dstStride];
    if ( rowsWritten < dstHeight )
    {
        rowBytes = 2u * dstStride;
        padRowsLeft = dstHeight - rowsWritten;
        do
        {
            /* Edge clamp: copy the last row until dstHeight rows are written */
            memcpy(dst, lastRow, 4 * (rowBytes >> 2));
            memcpy(&dst[2 * (rowBytes >> 2)], &lastRow[2 * (rowBytes >> 2)], rowBytes & 3);
            dst += dstStride;
            --padRowsLeft;
        }
        while ( padRowsLeft );
    }
    return dst;
}

/** @brief Converts a CI4 texture to a 32-bit RGB(A) texture through the palette. */
uint32_t *__fastcall d3d_ConvCI4_32bpp_580B20(
        uint32_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        uint8_t *palette,
        uint8_t *colorKey,
        uint8_t paletteHasAlpha)
{
    uint16_t evenWidth;
    uint16_t rowsWritten;
    uint16_t column;
    char index;
    uint8_t *entry;
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    uint8_t alpha;
    uint32_t fillTexel;
    unsigned int k;
    uint32_t *lastRow;
    int rowsLeft;
    int padRowsLeft;

    evenWidth = (uint16_t)((srcWidth + 1) & 0xFFFE);
    rowsWritten = 0;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            column = 0;
            if ( evenWidth )
            {
                do
                {
                    /* Even column: high nibble; odd column: low nibble, then advance src */
                    if ( (column & 1) != 0 )
                        index = (char)(*src++ & 0xF);
                    else
                        index = (char)(*src >> 4);
                    if ( !paletteHasAlpha )
                    {
                        /* 3-byte RGB entries */
                        entry = &palette[(uint8_t)(3 * index)];
                        red = entry[0];
                        green = entry[1];
                        blue = entry[2];
                        alpha = hal_InvertAlphaOnConv_6D26FC != 0 ? 0 : 0xFF;
                    }
                    else
                    {
                        /* 4-byte RGBA entries */
                        entry = &palette[(uint8_t)(4 * index)];
                        red = entry[0];
                        green = entry[1];
                        blue = entry[2];
                        if ( !hal_InvertAlphaOnConv_6D26FC )
                            alpha = entry[3];
                        else
                            alpha = (uint8_t)(-1 - entry[3]);
                    }
                    /* The colour key overrides the palette alpha */
                    if ( colorKey )
                        alpha = (red == colorKey[0] && green == colorKey[1] && blue == colorKey[2]) ? 0 : 0xFF;
                    *dst++ = ((uint32_t)(red >> (8 - rBits)) << rShift)
                           | ((uint32_t)(green >> (8 - gBits)) << gShift)
                           | ((uint32_t)(blue >> (8 - bBits)) << bShift)
                           | ((uint32_t)(alpha >> (8 - aBits)) << aShift);
                    ++column;
                }
                while ( column < evenWidth );
            }
            if ( column < dstStride )
            {
                /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                fillTexel = dst[-1];
                for ( k = 0; k < (unsigned int)(dstStride - column); ++k )
                    dst[k] = fillTexel;
                dst += dstStride - column;
            }
            --rowsLeft;
        }
        while ( rowsLeft );
        rowsWritten = srcHeight;
    }
    lastRow = &dst[-(int)dstStride];
    if ( rowsWritten < dstHeight )
    {
        padRowsLeft = dstHeight - rowsWritten;
        do
        {
            /* Edge clamp: copy the last row until dstHeight rows are written */
            memcpy(dst, lastRow, 4u * dstStride);
            dst += dstStride;
            --padRowsLeft;
        }
        while ( padRowsLeft );
    }
    return dst;
}

/** @brief Converts a CI8 texture to a 16-bit RGB(A) texture through the palette. */
uint16_t *__fastcall d3d_ConvCI8_16bpp_580DE0(
        uint16_t dstStride,
        uint16_t *dst,
        int ebxScratch, /* ebx is not an input */
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        uint8_t *palette,
        uint8_t *colorKey,
        uint8_t paletteHasAlpha)
{
    uint16_t rowsWritten;
    uint16_t texelsWritten;
    int16_t index;
    uint8_t *entry;
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    uint8_t alpha;
    unsigned int padTexels;
    uint32_t fillDword;
    unsigned int k;
    uint16_t *padTail;
    int padOdd;
    uint16_t *lastRow;
    int texelsLeft;
    int rowsLeft;
    int padRowsLeft;
    unsigned int rowBytes;
    (void)ebxScratch; /* ebx is not an input: fillDword below plays its role */

    rowsWritten = 0;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            texelsWritten = 0;
            if ( srcWidth )
            {
                texelsLeft = srcWidth;
                do
                {
                    index = (int16_t)*src++;
                    if ( paletteHasAlpha )
                    {
                        /* 4-byte RGBA entries, offset computed in 16 bits */
                        entry = &palette[(uint16_t)(4 * index)];
                        red = entry[0];
                        green = entry[1];
                        blue = entry[2];
                        if ( hal_InvertAlphaOnConv_6D26FC )
                            alpha = (uint8_t)(-1 - entry[3]);
                        else
                            alpha = entry[3];
                    }
                    else
                    {
                        /* 3-byte RGB entries, offset computed in 16 bits */
                        entry = &palette[(uint16_t)(3 * index)];
                        red = entry[0];
                        blue = entry[2];
                        green = entry[1];
                        alpha = hal_InvertAlphaOnConv_6D26FC != 0 ? 0 : 0xFF;
                    }
                    /* The colour key overrides the palette alpha */
                    if ( colorKey )
                    {
                        if ( red == colorKey[0] && green == colorKey[1] && blue == colorKey[2] )
                            alpha = 0;
                        else
                            alpha = 0xFF;
                    }
                    *dst++ = (uint16_t)(((uint8_t)(red >> (8 - rBits)) << rShift)
                                        | ((uint8_t)(green >> (8 - gBits)) << gShift)
                                        | ((uint8_t)(blue >> (8 - bBits)) << bShift)
                                        | ((uint8_t)(alpha >> (8 - aBits)) << aShift));
                }
                while ( --texelsLeft );
                texelsWritten = srcWidth;
            }
            if ( texelsWritten < dstStride )
            {
                /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                padTexels = (unsigned int)dstStride - texelsWritten;
                fillDword = ((uint32_t)dst[-1] << 16) | dst[-1];
                for ( k = 0; k < (padTexels >> 1); ++k )
                    ((uint32_t *)dst)[k] = fillDword;
                padTail = &dst[2 * (padTexels >> 1)];
                for ( padOdd = padTexels & 1; padOdd; --padOdd )
                    *padTail++ = (uint16_t)fillDword;
                dst += padTexels;
            }
            --rowsLeft;
        }
        while ( rowsLeft );
        rowsWritten = srcHeight;
    }
    lastRow = &dst[-(int)dstStride];
    if ( rowsWritten < dstHeight )
    {
        rowBytes = 2u * dstStride;
        padRowsLeft = dstHeight - rowsWritten;
        do
        {
            /* Edge clamp: copy the last row until dstHeight rows are written */
            memcpy(dst, lastRow, 4 * (rowBytes >> 2));
            memcpy(&dst[2 * (rowBytes >> 2)], &lastRow[2 * (rowBytes >> 2)], rowBytes & 3);
            dst += dstStride;
            --padRowsLeft;
        }
        while ( padRowsLeft );
    }
    return dst;
}

/** @brief Converts a CI8 texture to a 32-bit RGB(A) texture through the palette. */
uint32_t *__fastcall d3d_ConvCI8_32bpp_581030(
        uint32_t *dst,
        uint16_t dstStride,
        uint16_t dstHeight,
        uint8_t *src,
        uint16_t srcWidth,
        uint16_t srcHeight,
        uint8_t rShift,
        uint8_t rBits,
        uint8_t gShift,
        uint8_t gBits,
        uint8_t bShift,
        uint8_t bBits,
        uint8_t aShift,
        uint8_t aBits,
        uint8_t *palette,
        uint8_t *colorKey,
        uint8_t paletteHasAlpha)
{
    uint16_t rowsWritten;
    uint16_t texelsWritten;
    int16_t index;
    uint8_t *entry;
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    uint8_t alpha;
    uint32_t fillTexel;
    unsigned int k;
    uint32_t *lastRow;
    int texelsLeft;
    int rowsLeft;
    int padRowsLeft;

    rowsWritten = 0;
    if ( srcHeight )
    {
        rowsLeft = srcHeight;
        do
        {
            texelsWritten = 0;
            if ( srcWidth )
            {
                texelsLeft = srcWidth;
                do
                {
                    index = (int16_t)*src++;
                    if ( paletteHasAlpha )
                    {
                        /* 4-byte RGBA entries, offset computed in 16 bits */
                        entry = &palette[(uint16_t)(4 * index)];
                        red = entry[0];
                        green = entry[1];
                        blue = entry[2];
                        if ( hal_InvertAlphaOnConv_6D26FC )
                            alpha = (uint8_t)(-1 - entry[3]);
                        else
                            alpha = entry[3];
                    }
                    else
                    {
                        /* 3-byte RGB entries, offset computed in 16 bits */
                        entry = &palette[(uint16_t)(3 * index)];
                        red = entry[0];
                        green = entry[1];
                        blue = entry[2];
                        alpha = hal_InvertAlphaOnConv_6D26FC != 0 ? 0 : 0xFF;
                    }
                    /* The colour key overrides the palette alpha */
                    if ( colorKey )
                        alpha = (red == colorKey[0] && green == colorKey[1] && blue == colorKey[2]) ? 0 : 0xFF;
                    *dst++ = ((uint32_t)(red >> (8 - rBits)) << rShift)
                           | ((uint32_t)(green >> (8 - gBits)) << gShift)
                           | ((uint32_t)(blue >> (8 - bBits)) << bShift)
                           | ((uint32_t)(alpha >> (8 - aBits)) << aShift);
                }
                while ( --texelsLeft );
                texelsWritten = srcWidth;
            }
            if ( texelsWritten < dstStride )
            {
                /* Edge clamp: fill the rest of the row up to dstStride with the last written texel */
                fillTexel = dst[-1];
                for ( k = 0; k < (unsigned int)(dstStride - texelsWritten); ++k )
                    dst[k] = fillTexel;
                dst += dstStride - texelsWritten;
            }
            --rowsLeft;
        }
        while ( rowsLeft );
        rowsWritten = srcHeight;
    }
    lastRow = &dst[-(int)dstStride];
    if ( rowsWritten < dstHeight )
    {
        padRowsLeft = dstHeight - rowsWritten;
        do
        {
            /* Edge clamp: copy the last row until dstHeight rows are written */
            memcpy(dst, lastRow, 4u * dstStride);
            dst += dstStride;
            --padRowsLeft;
        }
        while ( padRowsLeft );
    }
    return dst;
}
