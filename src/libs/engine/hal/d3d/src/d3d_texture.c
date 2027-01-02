/**
 * @file d3d_texture.c
 * @brief Direct3D texture management: pixel conversion dispatch, palette
 *        catalog, texture catalog, texture-format enumeration and
 *        matching, device texture-coordinate quirks.
 *
 * Functions in address order (0x571210..0x573D07):
 *   d3d_ConvertPixels_571210, palette catalog (0x571F50..0x5722E0),
 *   d3d_GetTexturePaletteSlot_572440, d3d_FreeTexture_572460,
 *   d3d_CreateTexture_5724B0, d3d_CalcTexInfo_5727E0,
 *   d3d_GetPalette_572E20, d3d_GetTexSize_572E40,
 *   d3d_CheckTexFormat_572E80, d3d_PrepareTextureUpload_572EA0,
 *   d3d_UploadTextureData_572F10, d3d_ExtractBitInfo_573010,
 *   d3d_GetTexturePixelFormat_573070, d3d_GetTextureFormat_573160,
 *   d3d_GetAlphaTestSupported_573180, d3d_InitTextures_573190,
 *   d3d_DetectDeviceQuirks_5739F0, d3d_EnumTextureFormatsCallback_573A40,
 *   d3d_ScoreFormatMatch_573BF0, d3d_FreeAllTextures_573CE0.
 *
 * HAL format word (d3d_texture::format): low nibble = source class
 * (0 = 16-colour paletted, 1 = 256-colour paletted, 2 = 16-bit
 * ARGB1555, 3 = 24-bit RGB / 32-bit RGBA with bit 15, 4 = 4-bit
 * intensity / IA44 with bit 15, 5 = 8-bit intensity / IA88 with bit 15);
 * flags 0x8000 source alpha, 0x4000 colour key, 0x2000 alpha from
 * intensity, 0x1000 single level, 0x800 / 0x400 4-bit / 8-bit alpha map.
 *
 * Original source file: d3d_texture.c.
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>
#include <ddraw.h>
#include <d3d.h>

#include "d3d/types.h"

#include "hal/types.h"
#include "hal/convert.h"
#include "hal/state.h"
#include "hal/texture.h"

#include "gsys/log.h"
#include "gsys/memory.h"

#include "internal/d3d_internal.h"

/* The original _assert reports and returns; execution continues. */
#define _assert(msg, file, line)  gsys_ReportAssert((msg), (file), (unsigned)(line))

/* ------------------------------------------------------------------ */
/*  Data                                                               */
/* ------------------------------------------------------------------ */

/** @brief Device texture-coordinate mode table, terminated by vendorId 0. */
struct d3d_device_quirk d3d_DeviceQuirkTable_63B248[4] = {
    { 4098, 18256, 1u, "" },   /* 1002h:4750h ATI 3D Rage Pro       */
    { 4818,    24, 2u, "" },   /* 12D2h:0018h NVIDIA/SGS Riva 128   */
    { 4451,  8192, 3u, "" },   /* 1163h:2000h Rendition Verite 2x00 */
    {    0,     0, 0u, "" }    /* terminator                        */
};
_Static_assert(sizeof(d3d_DeviceQuirkTable_63B248) == 48,
               "d3d_DeviceQuirkTable_63B248 must be 4 x 12 B");

static const char FALSE_63B278[] = "FALSE";
static const char D3D_TEXTURE_C_63B280[] = "d3d_texture.c";
static const char CREATING_PALETTE_63B290[] = "creating palette";
static const char CREATING_TEXTURE_SURFACE_63B2A4[] = "creating texture surface";
static const char LOCKING_TEXTURE_SURFACE_63B2C0[] = "locking texture surface";
static const char UNLOCKING_TEXTURE_SURFACE_63B2D8[] = "unlocking texture surface";
static const char QUERYING_TEXTURE_INTERFACE_63B2F4[] = "querying texture interface";
static const char SETTING_PALETTE_63B310[] = "setting palette";
static const char IW_LTEQ_D3D_HAL_CAPS_DWMAXTEXTUREWIDTH_63B320[] =
    "*iw<=d3d.hal_caps.dwMaxTextureWidth";
static const char IH_LTEQ_D3D_HAL_CAPS_DWMAXTEXTUREHEIGHT_63B344[] =
    "*ih<=d3d.hal_caps.dwMaxTextureHeight";
static const char TEXANIM_LOCK_63B36C[] = "texanim-lock";
static const char TEXANIM_UNLOCK_63B37C[] = "texanim-unlock";
static const char MINI_NEQ_0XFFFF_63B38C[] = "mini!=0xFFFF";

/** @brief Texture slot table: 2048 descriptors, NULL = free. */
struct d3d_texture *d3d_Textures_72BCC0[2048];

/** @brief Enumerated texture formats (at most 16). */
struct d3d_texture_format d3d_TextureFormats_72DCE0[16];

/** @brief Number of populated entries in d3d_TextureFormats_72DCE0. */
uint8_t d3d_TextureFormatCount_72DFA0;

/** @brief Palette slot table: 2048 slots, data == NULL = free. */
struct d3d_palette_slot d3d_PaletteSlots_734500[2048];

/* Destination format for a HAL format class (see d3d_InitTextures_573190). */
#define D3D_CLASS_FORMAT(idx) \
    (&d3d_TextureFormats_72DCE0[hal_FormatPreferenceTable_6D022C.data[(idx)]])

/* The eight channel shift / bit-count arguments of a converter call. */
#define D3D_FMT_CHANNELS(fmt) \
    (fmt)->rShift, (fmt)->rBits, (fmt)->gShift, (fmt)->gBits, \
    (fmt)->bShift, (fmt)->bBits, (fmt)->aShift, (fmt)->aBits

/* ------------------------------------------------------------------ */
/*  d3d_ConvertPixels_571210                                           */
/* ------------------------------------------------------------------ */

/** @brief Converts every mip level of a texture's source pixels into the locked destination surface,
 *  choosing a converter by source format class and by the preferred Direct3D texture format.
 *  Original: d3d_texture.c */
char __fastcall d3d_ConvertPixels_571210(char *dst,
                                         uint16_t texIndex,
                                         char **srcData,
                                         char *paletteData,
                                         uint8_t alphaMapScaleExp,
                                         uint8_t *colorKey)
{
    struct d3d_texture *tex;
    const struct d3d_texture_format *dstFmt;
    unsigned int dstWidth;
    unsigned int dstHeight;
    int mipLevel;
    uint16_t format;
    uint16_t dstType;
    char keepsPalette;
    uint16_t srcWidth;
    uint16_t srcHeight;
    struct hal_blend_source alphaMapArgs;
    int alphaMapFormat;
    uint8_t convFlags;
    uint8_t *src;

    tex = d3d_Textures_72BCC0[texIndex];
    hal_SetInvertAlphaOnConv_57C8D0(d3d_InvertAlpha_73A784); /* converters that read it invert only the alpha texels they name; key and blend-plane alpha are never inverted */
    dstWidth = tex->texWidth;
    srcWidth = tex->srcWidth;
    dstHeight = tex->texHeight;
    srcHeight = tex->srcHeight;
    mipLevel = 0;
    keepsPalette = 1;
    if ( !tex->mipCount )
        return 1;
    for ( ;; )
    {
        format = tex->format;
        src = (uint8_t *)srcData[mipLevel];
        switch ( format & 0xF )
        {
            case 0: /* 16-colour paletted source */
                if ( (format & 0x8000u) == 0 )
                {
                    if ( colorKey )
                    {
                        dstFmt = D3D_CLASS_FORMAT(195);
                        if ( (dstFmt->kind & 0xF) == 2 )
                            dst = (char *)hal_ConvCI4_16bpp_5808A0(
                                (uint16_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight, src, srcWidth, srcHeight,
                                D3D_FMT_CHANNELS(dstFmt), (uint8_t *)paletteData, colorKey, 0);
                        else
                            dst = (char *)hal_ConvCI4_32bpp_580B20(
                                (uint32_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight, src, srcWidth, srcHeight,
                                D3D_FMT_CHANNELS(dstFmt), (uint8_t *)paletteData, colorKey, 0);
                        keepsPalette = 0; /* palette expanded into direct colour: no palette is attached to this texture */
                        break;
                    }
                    dstFmt = D3D_CLASS_FORMAT(200);
                    dstType = dstFmt->kind & 0xF;
                    if ( !dstType )
                    {
                        dst = (char *)hal_ConvCI4_CI4_57D8F0((uint8_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                             src, srcWidth, srcHeight, (uint8_t *)paletteData, 1u);
                        break;
                    }
                    if ( dstType == 1 )
                    {
                        dst = (char *)hal_ConvPal4bppToIdxCkey_57D780((uint8_t *)dst,
                                (uint16_t)dstWidth, (uint16_t)dstHeight, src,
                                srcWidth, srcHeight,
                                (uint8_t *)paletteData, NULL);
                        break;
                    }
                    if ( dstType == 2 )
                        dst = (char *)hal_ConvCI4_16bpp_5808A0((uint16_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                               src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt),
                                                               (uint8_t *)paletteData, NULL, 0);
                    else
                        dst = (char *)hal_ConvCI4_32bpp_580B20((uint32_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                               src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt),
                                                               (uint8_t *)paletteData, NULL, 0);
                    keepsPalette = 0;
                }
                else
                {
                    dstFmt = D3D_CLASS_FORMAT(195);
                    if ( (dstFmt->kind & 0xF) == 2 )
                        dst = (char *)hal_ConvCI4_16bpp_5808A0((uint16_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                               src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt),
                                                               (uint8_t *)paletteData, colorKey, 1);
                    else
                        dst = (char *)hal_ConvCI4_32bpp_580B20((uint32_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                               src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt),
                                                               (uint8_t *)paletteData, colorKey, 1);
                    keepsPalette = 0;
                }
                break;

            case 1: /* 256-colour paletted source */
                /* The 16-bit converter's third register argument is EBX,
                 * which the callee saves before reading; 0 is passed. */
                if ( (format & 0x8000u) == 0 )
                {
                    if ( colorKey )
                    {
                        dstFmt = D3D_CLASS_FORMAT(199);
                        if ( (dstFmt->kind & 0xF) == 2 )
                            dst = (char *)hal_ConvCI8_16bpp_580DE0(
                                (uint16_t)dstWidth, (uint16_t *)dst, 0, (uint16_t)dstHeight, src, srcWidth, srcHeight,
                                D3D_FMT_CHANNELS(dstFmt), (uint8_t *)paletteData, colorKey, 0);
                        else
                            dst = (char *)hal_ConvCI8_32bpp_581030(
                                (uint32_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight, src, srcWidth, srcHeight,
                                D3D_FMT_CHANNELS(dstFmt), (uint8_t *)paletteData, colorKey, 0);
                        keepsPalette = 0;
                        break;
                    }
                    dstFmt = D3D_CLASS_FORMAT(194);
                    dstType = dstFmt->kind & 0xF;
                    if ( dstType == 1 )
                    {
                        dst = hal_ConvPal8bppToIdxCkey_57DC70(dst,
                                (uint16_t)dstWidth, (uint16_t)dstHeight, (char *)src,
                                srcWidth, srcHeight,
                                (uint8_t *)paletteData, NULL);
                        break;
                    }
                    if ( dstType == 2 )
                        dst = (char *)hal_ConvCI8_16bpp_580DE0(
                            (uint16_t)dstWidth, (uint16_t *)dst, 0, (uint16_t)dstHeight, src, srcWidth, srcHeight,
                            D3D_FMT_CHANNELS(dstFmt), (uint8_t *)paletteData, NULL, 0);
                    else
                        dst = (char *)hal_ConvCI8_32bpp_581030((uint32_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                               src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt),
                                                               (uint8_t *)paletteData, NULL, 0);
                    keepsPalette = 0;
                }
                else
                {
                    dstFmt = D3D_CLASS_FORMAT(199);
                    if ( (dstFmt->kind & 0xF) == 2 )
                        dst = (char *)hal_ConvCI8_16bpp_580DE0(
                            (uint16_t)dstWidth, (uint16_t *)dst, 0, (uint16_t)dstHeight, src, srcWidth, srcHeight,
                            D3D_FMT_CHANNELS(dstFmt), (uint8_t *)paletteData, colorKey, 1);
                    else
                        dst = (char *)hal_ConvCI8_32bpp_581030((uint32_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                               src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt),
                                                               (uint8_t *)paletteData, colorKey, 1);
                    keepsPalette = 0;
                }
                break;

            case 2: /* 16-bit ARGB1555 source */
            {
                uint8_t *argColorKey;
                struct hal_blend_source *argAlphaMapArgs;

                if ( (format & 0x800) != 0 || (format & 0x400) != 0 )
                {
                    /* alpha-map argument pair {srcData[mipLevel + 1], alphaMapScaleExp};
                     * the converter upscales the map via hal_UpscaleTexture_57C8E0 */
                    alphaMapArgs.alphaPlane = (uint8_t *)srcData[mipLevel + 1];
                    alphaMapArgs.scaleExponent = alphaMapScaleExp;
                    alphaMapFormat = ((format & 0x800) != 0) ? 1 : 2;
                    argAlphaMapArgs = &alphaMapArgs;
                    argColorKey = NULL;
                    dstFmt = D3D_CLASS_FORMAT(203);
                }
                else
                {
                    argAlphaMapArgs = NULL;
                    alphaMapFormat = 0;
                    argColorKey = colorKey;
                    dstFmt = D3D_CLASS_FORMAT(197);
                }
                if ( (dstFmt->kind & 0xF) == 2 )
                    dst = hal_ConvARGB1555_16bpp_57E9E0(dst, (uint16_t)dstWidth,
                            (uint16_t)dstHeight, (uint16_t *)src, srcWidth, srcHeight,
                            D3D_FMT_CHANNELS(dstFmt), argColorKey,
                            alphaMapFormat, argAlphaMapArgs);
                else
                    dst = (char *)hal_ConvARGB1555_32bpp_57ECA0(
                        (uint32_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight, (uint16_t *)src, srcWidth, srcHeight,
                        D3D_FMT_CHANNELS(dstFmt), argColorKey, alphaMapFormat, argAlphaMapArgs);
                break;
            }

            case 3: /* 24-bit RGB source, bit 15: 32-bit RGBA */
                if ( (format & 0x8000u) == 0 )
                {
                    dstFmt = D3D_CLASS_FORMAT(196);
                    if ( (dstFmt->kind & 0xF) == 2 )
                        dst = hal_ConvRGB24_16bpp_57EFA0(dst, (uint16_t)dstWidth,
                                (uint16_t)dstHeight, src, srcWidth, srcHeight,
                                D3D_FMT_CHANNELS(dstFmt), colorKey);
                    else
                        dst = (char *)hal_ConvRGB24_32bpp_57F260((uint32_t *)dst, (uint16_t)dstWidth,
                                                                 (uint16_t)dstHeight, src, srcWidth, srcHeight,
                                                                 D3D_FMT_CHANNELS(dstFmt), colorKey);
                }
                else
                {
                    dstFmt = D3D_CLASS_FORMAT(202);
                    /* hal_ConvRGBA32_16bpp_57F430: third register argument is EBX
                     * (saved by the callee before any read); 0 is passed. */
                    if ( (dstFmt->kind & 0xF) == 2 )
                        dst = hal_ConvRGBA32_16bpp_57F430((uint16_t)dstWidth, dst, 0,
                                (int)dstHeight, src, srcWidth, srcHeight,
                                D3D_FMT_CHANNELS(dstFmt), NULL);
                    else
                        dst = (char *)hal_ConvRGBA32_32bpp_57F5A0((uint32_t *)dst, (uint16_t)dstWidth,
                                                                  (uint16_t)dstHeight, src, srcWidth, srcHeight,
                                                                  D3D_FMT_CHANNELS(dstFmt), NULL);
                }
                break;

            case 4: /* 4-bit intensity source, bit 15: IA44 */
                if ( (format & 0x8000u) != 0 )
                {
                    dstFmt = D3D_CLASS_FORMAT(193);
                    dstType = dstFmt->kind & 0xF;
                    if ( dstType == 5 )
                    {
                        if ( dstFmt->gBits == 4 )
                            dst = (char *)hal_ConvIA44_LumAlpha4_57DEA0((uint8_t *)dst,
                                    (uint16_t)dstWidth, (uint16_t)dstHeight, src,
                                    srcWidth, srcHeight, 0);
                        else
                            dst = (char *)hal_ConvIA44_Lum8_57E140((uint8_t *)dst, (uint16_t)dstWidth,
                                                                   (uint16_t)dstHeight, src, srcWidth, srcHeight, NULL);
                    }
                    else if ( dstType == 2 )
                        dst =
                            (char *)hal_ConvIA44_16bpp_57FFD0((uint16_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                              src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt), NULL);
                    else
                        dst =
                            (char *)hal_ConvIA44_32bpp_580430((uint32_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                              src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt), NULL);
                    break;
                }
                if ( (format & 0x2000) != 0 )
                {
                    dstFmt = D3D_CLASS_FORMAT(193);
                    dstType = dstFmt->kind & 0xF;
                    if ( dstType == 5 )
                    {
                        if ( dstFmt->gBits == 4 )
                            dst =
                                (char *)hal_ConvI4_Lum4_57D390((uint8_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                               src, srcWidth, srcHeight, NULL, 4);
                        else
                            dst = hal_ConvI4_Lum8_57CAE0(dst, (uint16_t)dstWidth,
                                    (uint16_t)dstHeight, (char *)src, srcWidth,
                                    srcHeight, NULL, 12);
                    }
                    else if ( dstType == 2 )
                        dst = (char *)hal_ConvI4_16bpp_57F740((uint16_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                              src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt), NULL,
                                                              4);
                    else
                        dst = (char *)hal_ConvI4_32bpp_57FB70((uint32_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                              src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt), NULL,
                                                              4);
                    break;
                }
                if ( (format & 0xC00) == 0 )
                {
                    if ( (format & 0x4000) != 0 )
                    {
                        dstFmt = D3D_CLASS_FORMAT(193);
                        dstType = dstFmt->kind & 0xF;
                        if ( dstType == 5 )
                        {
                            if ( dstFmt->gBits == 4 )
                                dst = (char *)hal_ConvI4_Lum4_57D390((uint8_t *)dst, (uint16_t)dstWidth,
                                                                     (uint16_t)dstHeight, src, srcWidth, srcHeight,
                                                                     colorKey, 0);
                            else
                                dst = hal_ConvI4_Lum8_57CAE0(dst, (uint16_t)dstWidth,
                                        (uint16_t)dstHeight, (char *)src, srcWidth,
                                        srcHeight, (char *)colorKey, 8);
                        }
                        else if ( dstType == 2 )
                            dst = (char *)hal_ConvI4_16bpp_57F740((uint16_t *)dst, (uint16_t)dstWidth,
                                                                  (uint16_t)dstHeight, src, srcWidth, srcHeight,
                                                                  D3D_FMT_CHANNELS(dstFmt), colorKey, 0);
                        else
                            dst = (char *)hal_ConvI4_32bpp_57FB70((uint32_t *)dst, (uint16_t)dstWidth,
                                                                  (uint16_t)dstHeight, src, srcWidth, srcHeight,
                                                                  D3D_FMT_CHANNELS(dstFmt), colorKey, 0);
                    }
                    else
                    {
                        dstFmt = D3D_CLASS_FORMAT(201);
                        dstType = dstFmt->kind & 0xF;
                        if ( dstType == 5 )
                        {
                            if ( dstFmt->gBits == 4 )
                            {
                                convFlags = dstFmt->aBits ? 4 : 0;
                                dst = (char *)hal_ConvI4_Lum4_57D390((uint8_t *)dst, (uint16_t)dstWidth,
                                                                     (uint16_t)dstHeight, src, srcWidth, srcHeight,
                                                                     NULL, convFlags);
                            }
                            else
                            {
                                convFlags = dstFmt->aBits ? 12 : 8;
                                dst = hal_ConvI4_Lum8_57CAE0(dst, (uint16_t)dstWidth,
                                        (uint16_t)dstHeight, (char *)src, srcWidth,
                                        srcHeight, NULL, (char)convFlags);
                            }
                        }
                        else if ( dstType == 2 )
                            dst = (char *)hal_ConvI4_16bpp_57F740((uint16_t *)dst, (uint16_t)dstWidth,
                                                                  (uint16_t)dstHeight, src, srcWidth, srcHeight,
                                                                  D3D_FMT_CHANNELS(dstFmt), NULL, 0);
                        else
                            dst = (char *)hal_ConvI4_32bpp_57FB70((uint32_t *)dst, (uint16_t)dstWidth,
                                                                  (uint16_t)dstHeight, src, srcWidth, srcHeight,
                                                                  D3D_FMT_CHANNELS(dstFmt), NULL, 0);
                    }
                    break;
                }
                /* alpha-map pixel format: 1 = 4-bit nibble-packed (0x800), 2 = 8-bit (0x400) */
                alphaMapFormat = 2 - ((format & 0x800) != 0);
                alphaMapArgs.alphaPlane = (uint8_t *)srcData[mipLevel + 1];
                alphaMapArgs.scaleExponent = alphaMapScaleExp;
                dstFmt = D3D_CLASS_FORMAT(193);
                dstType = dstFmt->kind & 0xF;
                if ( dstType == 5 )
                {
                    if ( dstFmt->gBits == 4 )
                    {
                        /* kind-5 destination with gBits == 4 has no alpha-map
                         * converter: asserts, then continues with dst not
                         * advanced for this level */
                        _assert(FALSE_63B278, D3D_TEXTURE_C_63B280, 292);
                        break;
                    }
                    dst = (char *)hal_ConvI4Blend_Lum8_57CE90((uint8_t *)dst,
                            (uint16_t)dstWidth, (uint16_t)dstHeight, src, srcWidth,
                            srcHeight, alphaMapFormat,
                            &alphaMapArgs);
                }
                else if ( dstType == 2 )
                    dst = (char *)hal_ConvI4Blend_16bpp_57CF50((uint16_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                               src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt),
                                                               alphaMapFormat, &alphaMapArgs);
                else
                    dst = (char *)hal_ConvI4Blend_32bpp_57D150((uint32_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                               src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt),
                                                               alphaMapFormat, &alphaMapArgs);
                break;

            case 5: /* 8-bit intensity source, bit 15: IA88 */
                if ( (format & 0x8000u) != 0 )
                {
                    dstFmt = D3D_CLASS_FORMAT(198);
                    dstType = dstFmt->kind & 0xF;
                    if ( dstType == 5 )
                    {
                        if ( dstFmt->gBits == 4 )
                            dst = (char *)hal_ConvIA88_Lum4_57E0B0((uint8_t *)dst, (uint16_t)dstWidth,
                                                                   (uint16_t)dstHeight, src, srcWidth, srcHeight, NULL);
                        else
                            dst = (char *)hal_ConvIA88_Lum8_57E920((uint16_t *)dst,
                                    (uint16_t)dstWidth, (uint16_t)dstHeight, (int16_t *)src,
                                    srcWidth, srcHeight, 0);
                    }
                    else if ( dstType == 2 )
                        /* third register argument is EBX (saved by the callee
                         * before any read); 0 is passed */
                        dst =
                            (char *)hal_ConvIA88_16bpp_580220((uint16_t *)dst, (int)dstWidth, 0, (uint16_t)dstHeight,
                                                              src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt), NULL);
                    else
                        dst =
                            (char *)hal_ConvIA88_32bpp_580680((uint32_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                              src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt), NULL);
                    break;
                }
                if ( (format & 0xC00) != 0 && (format & 0x2000) == 0 )
                {
                    /* alpha-map pixel format: 1 = 4-bit nibble-packed (0x800), 2 = 8-bit (0x400) */
                    alphaMapFormat = 2 - ((format & 0x800) != 0);
                    alphaMapArgs.alphaPlane = (uint8_t *)srcData[mipLevel + 1];
                    alphaMapArgs.scaleExponent = alphaMapScaleExp;
                    dstFmt = D3D_CLASS_FORMAT(198);
                    dstType = dstFmt->kind & 0xF;
                    if ( dstType == 5 )
                    {
                        if ( dstFmt->gBits == 4 )
                            dst = (char *)hal_ConvI8Blend_Lum4_57E430((uint8_t *)dst, (uint16_t)dstWidth,
                                                                      (uint16_t)dstHeight, src, srcWidth, srcHeight,
                                                                      alphaMapFormat, &alphaMapArgs);
                        else
                            dst = (char *)hal_ConvI8Blend_Lum8_57E3A0((uint8_t *)dst,
                                    (uint16_t)dstWidth, (uint16_t)dstHeight, src, srcWidth,
                                    srcHeight, alphaMapFormat,
                                    &alphaMapArgs);
                    }
                    else if ( dstType == 2 )
                        dst = (char *)hal_ConvI8Blend_16bpp_57E4D0(
                            (uint16_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight, src, srcWidth, srcHeight,
                            D3D_FMT_CHANNELS(dstFmt), alphaMapFormat, &alphaMapArgs);
                    else
                        dst = (char *)hal_ConvI8Blend_32bpp_57E6F0(
                            (uint32_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight, src, srcWidth, srcHeight,
                            D3D_FMT_CHANNELS(dstFmt), alphaMapFormat, &alphaMapArgs);
                    break;
                }
                {
                    uint8_t *argColorKey;

                    if ( (format & 0x2000) != 0 )
                    {
                        dstFmt = D3D_CLASS_FORMAT(198);
                        argColorKey = NULL;
                        convFlags = 4;
                    }
                    else if ( (format & 0x4000) != 0 )
                    {
                        dstFmt = D3D_CLASS_FORMAT(198);
                        argColorKey = colorKey;
                        convFlags = 0;
                    }
                    else
                    {
                        dstFmt = D3D_CLASS_FORMAT(192);
                        argColorKey = NULL;
                        convFlags = 0;
                    }
                    dstType = dstFmt->kind & 0xF;
                    if ( dstType == 5 )
                    {
                        if ( dstFmt->gBits == 4 )
                            dst =
                                (char *)hal_ConvI8_Lum4_57D5C0((uint8_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                               src, srcWidth, srcHeight, argColorKey, convFlags);
                        else
                            dst = (char *)hal_ConvI8_Lum8_57E200((uint8_t *)dst,
                                    (uint16_t)dstWidth, (uint16_t)dstHeight, src,
                                    srcWidth, srcHeight, argColorKey, (char)convFlags);
                    }
                    else if ( dstType == 2 )
                        dst = (char *)hal_ConvI8_16bpp_57F960((uint16_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                              src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt),
                                                              argColorKey, convFlags);
                    else
                        dst = (char *)hal_ConvI8_32bpp_57FDB0((uint32_t *)dst, (uint16_t)dstWidth, (uint16_t)dstHeight,
                                                              src, srcWidth, srcHeight, D3D_FMT_CHANNELS(dstFmt),
                                                              argColorKey, convFlags);
                }
                break;

            default: /* classes 6..15: level skipped */
                break;
        }
        /* next mip level: all four dimensions halved as 16-bit values */
        dstWidth = (uint16_t)dstWidth >> 1;
        dstHeight = (uint16_t)dstHeight >> 1;
        srcWidth >>= 1;
        srcHeight >>= 1;
        if ( ++mipLevel >= (uint8_t)tex->mipCount )
            return keepsPalette;
    }
}

/* ------------------------------------------------------------------ */
/*  Palette catalog                                                    */
/* ------------------------------------------------------------------ */

/** @brief Returns the RGB24 palette copy cached in a palette slot. */
void *__fastcall d3d_GetPaletteData_571F50(uint16_t slot)
{
    return d3d_PaletteSlots_734500[slot].data;
}

/** @brief Frees a palette slot: its RGB24 copy and its IDirectDrawPalette. */
void __fastcall d3d_FreePalette_571F70(uint16_t slot)
{
    int slotIdx;
    IDirectDrawPalette *ddPalette;

    slotIdx = slot;
    if ( d3d_PaletteSlots_734500[slotIdx].data )
    {
        gsys_free_584960(d3d_PaletteSlots_734500[slot].data);
        d3d_PaletteSlots_734500[slotIdx].data = NULL;
        ddPalette = d3d_PaletteSlots_734500[slotIdx].ddPalette;
        if ( ddPalette )
            ddPalette->lpVtbl->Release(ddPalette); /* the ddPalette pointer is left in the slot */
    }
}

/** @brief Re-uploads the first entries of a slot's RGB24 copy into its IDirectDrawPalette. */
void __fastcall d3d_SetPaletteEntries_571FB0(uint16_t slot, uint16_t entryCount)
{
    int slotIdx;
    uint8_t *srcRgb;
    DWORD count;
    BYTE *dstGreen;
    int remaining;
    uint8_t red;
    IDirectDrawPalette *ddPalette;
    PALETTEENTRY entries[256];

    slotIdx = slot;
    srcRgb = d3d_PaletteSlots_734500[slotIdx].data;
    if ( srcRgb )
    {
        count = entryCount;
        if ( entryCount )
        {
            dstGreen = &entries[0].peGreen; /* RGB24 -> PALETTEENTRY {peRed, peGreen, peBlue, peFlags = 0} */
            remaining = entryCount;
            do
            {
                red = *srcRgb;
                srcRgb += 3;
                *(dstGreen - 1) = red;
                *dstGreen = *(srcRgb - 2);
                dstGreen[1] = *(srcRgb - 1);
                dstGreen[2] = 0;
                dstGreen += 4;
                --remaining;
            }
            while ( remaining );
        }
        ddPalette = d3d_PaletteSlots_734500[slotIdx].ddPalette;
        if ( ddPalette )
            ddPalette->lpVtbl->SetEntries(ddPalette, 0, 0, count, entries);
    }
}

/** @brief Copies RGB24 palette entries into the palette area appended to a texture upload buffer. */
char __fastcall d3d_CopyPaletteRange_572020(uint8_t *dst,
                                            uint8_t *src,
                                            uint8_t firstEntry,
                                            uint16_t endEntry,
                                            char srcHasAlpha,
                                            uint8_t *colorKey)
{
    int remaining;
    uint8_t channel;
    uint8_t *dstCursor;

    if ( srcHasAlpha || colorKey )
        return 0;
    if ( firstEntry < endEntry )
    {
        remaining = endEntry - firstEntry; /* firstEntry only shortens the run: copying starts at src[0] / dst[0] */
        do
        {
            channel = *src;
            src += 3;
            *dst = channel;
            dstCursor = dst + 1;
            *dstCursor++ = *(src - 2);
            *dstCursor = *(src - 1);
            dst = dstCursor + 1;
            --remaining;
        }
        while ( remaining );
    }
    return 1;
}

/** @brief Stores an RGB24 palette in a slot and creates its IDirectDrawPalette. */
uint16_t __fastcall d3d_CreatePalette_572080(uint16_t slot,
                                             uint8_t *rgbPalette,
                                             uint16_t entryCount)
{
    uint16_t slotSel;
    uint8_t *slotData;
    int slotIdx;
    int remaining;
    BYTE *dstGreen;
    uint8_t *srcBlue;
    BYTE red;
    HRESULT hr;
    uint16_t foundSlot;
    PALETTEENTRY entries[256];

    slotSel = slot;
    foundSlot = slot;
    if ( slot == 0xFFFF )
    {
        for ( foundSlot = 0; foundSlot < 0x800u; ++foundSlot )
        {
            if ( !d3d_PaletteSlots_734500[foundSlot].data )
                break;
        }
        slotSel = foundSlot;
    }
    if ( slotSel != 2048 )
    {
        slotData = (uint8_t *)gsys_Malloc_5846F0(3 * entryCount, 0); /* an explicit slot is refilled without freeing its previous data */
        slotIdx = slotSel;
        d3d_PaletteSlots_734500[slotIdx].data = slotData;
        if ( slotData )
        {
            memcpy(slotData, rgbPalette, 3 * (size_t)entryCount);
            d3d_PaletteSlots_734500[slotIdx].entryCount = entryCount;
            if ( entryCount )
            {
                remaining = entryCount;
                dstGreen = &entries[0].peGreen;
                srcBlue = rgbPalette + 2;
                do
                {
                    red = *(srcBlue - 2);
                    srcBlue += 3;
                    *(dstGreen - 1) = red;
                    *dstGreen = *(srcBlue - 4);
                    dstGreen[1] = *(srcBlue - 3);
                    dstGreen[2] = 0;
                    dstGreen += 4;
                    --remaining;
                }
                while ( remaining );
            }
            hr = d3d_DirectDraw4_72B588->lpVtbl->CreatePalette(
                    d3d_DirectDraw4_72B588,
                    (DWORD)((entryCount != 16 ? 68 : 1) | 8),
                    entries,
                    &d3d_PaletteSlots_734500[slotIdx].ddPalette,
                    NULL);
            if ( !hr )
                return foundSlot;
            d3d_LogError_577AF0(CREATING_PALETTE_63B290, hr);
            gsys_free_584960(d3d_PaletteSlots_734500[slotIdx].data);
            d3d_PaletteSlots_734500[slotIdx].data = NULL;
        }
    }
    return 0xFFFF;
}

/** @brief Stores an RGB24 palette in a slot without a DirectDraw palette. */
uint16_t __fastcall d3d_AllocPalette_5721E0(uint16_t slot,
                                            uint8_t *rgbPalette,
                                            uint16_t entryCount)
{
    uint16_t slotSel;
    int remaining;
    uint8_t *slotData;
    int slotIdx;
    BYTE *dstGreen;
    uint8_t *srcBlue;
    BYTE red;
    uint16_t result;
    uint16_t foundSlot;
    PALETTEENTRY entries[256];

    slotSel = slot;
    foundSlot = slot;
    if ( slot == 0xFFFF )
    {
        for ( slotSel = 0; slotSel < 0x800u; ++slotSel )
        {
            if ( !d3d_PaletteSlots_734500[slotSel].data )
                break;
        }
        foundSlot = slotSel;
    }
    if ( slotSel == 2048 )
        return 0xFFFF;
    remaining = entryCount;
    slotData = (uint8_t *)gsys_Malloc_5846F0(3 * entryCount, 0); /* an explicit slot is refilled without freeing its previous data */
    slotIdx = slotSel;
    d3d_PaletteSlots_734500[slotIdx].data = slotData;
    if ( !slotData )
        return 0xFFFF;
    memcpy(slotData, rgbPalette, 3 * (size_t)entryCount);
    d3d_PaletteSlots_734500[slotSel].entryCount = entryCount;
    if ( entryCount )
    {
        dstGreen = &entries[0].peGreen; /* PALETTEENTRY table is built but never used */
        srcBlue = rgbPalette + 2;
        do
        {
            red = *(srcBlue - 2);
            srcBlue += 3;
            *(dstGreen - 1) = red;
            *dstGreen = *(srcBlue - 4);
            dstGreen[1] = *(srcBlue - 3);
            dstGreen[2] = 0;
            dstGreen += 4;
            --remaining;
        }
        while ( remaining );
        slotSel = foundSlot;
    }
    result = slotSel;
    d3d_PaletteSlots_734500[slotIdx].ddPalette = NULL;
    return result;
}

/** @brief Rotates a run of entries in a slot's RGB24 palette by one entry and re-uploads the palette. */
char __fastcall d3d_CyclePaletteRange_5722E0(uint16_t slot,
                                             uint8_t firstEntry,
                                             uint16_t count,
                                             char direction)
{
    uint8_t *rgb;
    int rangeEnd;
    int rangeEndOfs;
    uint8_t *firstEntryPtr;
    uint8_t savedRed;
    uint8_t savedGreen;
    uint8_t savedBlue;
    int nextOfsWide;
    int ofs;
    uint8_t *lastEntryEnd;
    uint8_t savedRedUp;
    uint8_t savedGreenUp;
    uint8_t savedBlueUp;
    int firstOfs;
    int ofsWide;
    int ofsUp;

    rgb = d3d_PaletteSlots_734500[slot].data;
    if ( !rgb )
        return 0;
    rangeEnd = count + firstEntry;
    if ( rangeEnd >= d3d_PaletteSlots_734500[slot].entryCount )
        return 0;
    if ( direction >= 0 )
    {
        lastEntryEnd = &rgb[3 * rangeEnd];
        savedRedUp = *(lastEntryEnd - 3);
        savedGreenUp = *(lastEntryEnd - 2);
        savedBlueUp = *(lastEntryEnd - 1);
        firstOfs = 3 * firstEntry;
        /* only the low 16 bits of the walked offset are used */
        ofsWide = 3 * (firstEntry + count) - 3;
        for ( ofsUp = (uint16_t)ofsWide; (uint16_t)ofsWide > firstOfs; ofsUp = (uint16_t)ofsWide )
        {
            ofsWide -= 3;
            rgb[ofsUp] = rgb[ofsUp - 3];
            rgb[ofsUp + 1] = rgb[ofsUp - 2];
            rgb[ofsUp + 2] = rgb[ofsUp - 1];
        }
        *rgb = savedRedUp; /* wrapped entry goes to entry 0, not to firstEntry */
        rgb[2] = savedBlueUp;
        rgb[1] = savedGreenUp;
        d3d_SetPaletteEntries_571FB0(slot, count); /* uploads entries 0..count-1, not the rotated run */
        return 1;
    }
    else
    {
        rangeEndOfs = 3 * rangeEnd;
        firstEntryPtr = &rgb[3 * firstEntry];
        savedRed = *firstEntryPtr;
        savedGreen = firstEntryPtr[1];
        savedBlue = firstEntryPtr[2];
        nextOfsWide = 3 * (firstEntry + 1);
        ofs = (uint16_t)(3 * (firstEntry + 1));
        if ( ofs < rangeEndOfs )
        {
            do
            {
                nextOfsWide += 3;
                rgb[ofs - 3] = rgb[ofs];
                rgb[ofs - 2] = rgb[ofs + 1];
                rgb[ofs - 1] = rgb[ofs + 2];
                ofs = (uint16_t)nextOfsWide;
            }
            while ( (uint16_t)nextOfsWide < rangeEndOfs );
        }
        rgb[rangeEndOfs - 3] = savedRed;
        rgb[rangeEndOfs - 2] = savedGreen;
        rgb[rangeEndOfs - 1] = savedBlue;
        d3d_SetPaletteEntries_571FB0(slot, count);
        return 1;
    }
}

/* ------------------------------------------------------------------ */
/*  Texture catalog                                                    */
/* ------------------------------------------------------------------ */

/** @brief Returns the palette slot of a D3D texture. */
int16_t __fastcall d3d_GetTexturePaletteSlot_572440(uint16_t textureIndex)
{
    struct d3d_texture *tex;

    tex = d3d_Textures_72BCC0[textureIndex];
    if ( tex )
        return tex->paletteSlot;
    else
        return -1;
}

/** @brief Releases one slot of the D3D texture table. */
void __fastcall d3d_FreeTexture_572460(uint16_t textureIndex)
{
    struct d3d_texture *tex;
    struct d3d_texture **texSlot;
    uint16_t paletteSlot;

    tex = d3d_Textures_72BCC0[textureIndex];
    texSlot = &d3d_Textures_72BCC0[textureIndex];
    if ( tex )
    {
        paletteSlot = (uint16_t)tex->paletteSlot;
        if ( paletteSlot != 0xFFFF )
            d3d_FreePalette_571F70(paletteSlot);
        (*texSlot)->texture->lpVtbl->Release((*texSlot)->texture);
        (*texSlot)->surface->lpVtbl->Release((*texSlot)->surface);
        gsys_free_584960(*texSlot);
        *texSlot = NULL;
    }
}

/** @brief Creates a D3D texture: descriptor, managed surface, optional palette, converted texels. */
uint16_t __fastcall d3d_CreateTexture_5724B0(
        const struct d3d_create_texture_args *args)
{
    uint16_t slotIndex;
    struct d3d_texture *tex;
    IDirectDrawSurface4 **surfacePtr;
    HRESULT createResult;
    char *rgbPalette;
    uint16_t paletteEntries;
    uint16_t paletteSlot;
    IDirectDrawSurface4Vtbl *surfaceVtbl;
    IDirectDrawPalette *ddPalette;
    HRESULT setPaletteResult;
    HRESULT lockResult;
    uint8_t *colorKey;
    char keptIndices;
    HRESULT unlockResult;
    HRESULT queryResult;
    uint16_t texClass;
    uint16_t newIndex;
    struct d3d_texture **texSlot;
    DDSURFACEDESC2 surfaceDesc;
    uint16_t format = args->format;

    if ( args->existingIndex != 0xFFFF )
        d3d_FreeTexture_572460(args->existingIndex);
    for ( slotIndex = 0; slotIndex < 0x800u; ++slotIndex )
    {
        if ( !d3d_Textures_72BCC0[slotIndex] )
            break;
    }
    newIndex = slotIndex; /* first free slot of d3d_Textures_72BCC0; none of 2048 free -> 0xFFFF */
    if ( slotIndex == 2048 )
        return 0xFFFF;
    tex = (struct d3d_texture *)gsys_Malloc_5846F0(0x64u, 0); /* not zeroed: colorKey stays undefined unless the format is colour-keyed */
    texSlot = &d3d_Textures_72BCC0[slotIndex];
    *texSlot = tex;
    if ( !tex )
        return 0xFFFF;
    strcpy(tex->name, args->name);
    tex->format = format;
    tex->srcWidth = args->srcWidth;
    tex->srcHeight = args->srcHeight;
    if ( (format & 0x1000) != 0 )
        tex->mipCount = 1;
    else
        tex->mipCount = args->mipLevels;
    if ( (format & 0x4000) != 0 )
        memcpy(tex->colorKey, args->colorKeySrc, sizeof(tex->colorKey)); /* colour key: the 4 key bytes R, G, B, A */
    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize = 124;
    tex->pixelFormat = d3d_CalcTexInfo_5727E0(
            &tex->texWidth,
            &tex->texHeight,
            &surfaceDesc.ddpfPixelFormat,
            tex->texUScale,
            tex->texVScale,
            tex->texUHalfPixel,
            tex->texVHalfPixel,
            &tex->bufferSize,
            tex);
    if ( tex->mipCount != 1 )
        goto fail;
    surfaceDesc.dwFlags = 4103; /* DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT */
    surfaceDesc.ddsCaps.dwCaps = 4096; /* DDSCAPS_TEXTURE */
    surfaceDesc.ddsCaps.dwCaps2 = 16; /* DDSCAPS2_TEXTUREMANAGE */
    surfaceDesc.dwWidth = tex->texWidth;
    surfacePtr = &tex->surface;
    surfaceDesc.dwHeight = tex->texHeight;
    createResult = d3d_DirectDraw4_72B588->lpVtbl->CreateSurface(
            d3d_DirectDraw4_72B588, &surfaceDesc, &tex->surface, NULL);
    if ( createResult )
    {
        d3d_LogError_577AF0(CREATING_TEXTURE_SURFACE_63B2A4, createResult);
        goto fail;
    }
    (*surfacePtr)->lpVtbl->GetSurfaceDesc(*surfacePtr, &surfaceDesc);
    rgbPalette = args->srcPalette;
    if ( (surfaceDesc.ddpfPixelFormat.dwFlags & (DDPF_PALETTEINDEXED4 | DDPF_PALETTEINDEXED8)) != 0 )
    {
        /* PAL4 -> 16 entries, PAL8 -> 256 entries */
        paletteEntries = (surfaceDesc.ddpfPixelFormat.dwFlags & DDPF_PALETTEINDEXED4) ? 16 : 256;
        paletteSlot = d3d_CreatePalette_572080(0xFFFFu, (uint8_t *)args->srcPalette, paletteEntries);
        tex->paletteSlot = (int16_t)paletteSlot;
        if ( paletteSlot == 0xFFFF )
            goto release_fail;
        surfaceVtbl = (*surfacePtr)->lpVtbl;
        ddPalette = d3d_GetPalette_572E20(paletteSlot);
        setPaletteResult = surfaceVtbl->SetPalette(*surfacePtr, ddPalette);
        if ( setPaletteResult )
        {
            d3d_LogError_577AF0(SETTING_PALETTE_63B310, setPaletteResult);
            goto release_fail;
        }
        rgbPalette = args->srcPalette;
    }
    else
    {
        tex->paletteSlot = -1; /* direct-colour surface: no palette slot */
    }
    lockResult = (*surfacePtr)->lpVtbl->Lock(*surfacePtr, NULL, &surfaceDesc, 33, NULL); /* DDLOCK_WAIT | DDLOCK_WRITEONLY */
    if ( lockResult )
    {
        d3d_LogError_577AF0(LOCKING_TEXTURE_SURFACE_63B2C0, lockResult);
        goto release_fail;
    }
    if ( (format & 0x4000) != 0 )
        colorKey = tex->colorKey; /* colour key pointer only for HAL format bit 0x4000 */
    else
        colorKey = NULL;
    /* srcData = texInfo: hal_tex_info::data (+0) starts the per-level
     * source pointer array; returns 0 when a paletted source was expanded */
    keptIndices = d3d_ConvertPixels_571210(
            (char *)surfaceDesc.lpSurface,
            slotIndex,
            (char **)args->texInfo,
            rgbPalette,
            (uint8_t)args->alphaMapScaleExp,
            colorKey);
    unlockResult = (*surfacePtr)->lpVtbl->Unlock(*surfacePtr, NULL);
    if ( unlockResult )
    {
        d3d_LogError_577AF0(UNLOCKING_TEXTURE_SURFACE_63B2D8, unlockResult);
        goto release_fail;
    }
    queryResult = (*surfacePtr)->lpVtbl->QueryInterface(
            *surfacePtr,
            &IID_IDirect3DTexture2,
            (LPVOID *)&tex->texture);
    if ( queryResult )
    {
        d3d_LogError_577AF0(QUERYING_TEXTURE_INTERFACE_63B2F4, queryResult);
        goto release_fail;
    }
    texClass = tex->format & 0xF;
    if ( texClass <= 1u && !keptIndices )
        /* paletted source (class 0/1) converted to direct colour: cache its
         * RGB24 palette (16 or 256 entries) without a DirectDraw palette */
        tex->paletteSlot = (int16_t)d3d_AllocPalette_5721E0(
                0xFFFFu, (uint8_t *)rgbPalette, texClass != 0 ? 256 : 16);
    return newIndex;

release_fail:
    (*surfacePtr)->lpVtbl->Release(*surfacePtr);
fail:
    /* common failure exit: free the descriptor, clear the slot, return
     * 0xFFFF; a palette slot created above is not freed */
    gsys_free_584960(tex);
    *texSlot = NULL;
    return 0xFFFF;
}

/** @brief Computes surface size, pixel format, UV scales and buffer size of a new D3D texture.
 *  Original: d3d_texture.c */
DDPIXELFORMAT *__fastcall d3d_CalcTexInfo_5727E0(uint16_t *outTexWidth,
                                                 uint16_t *outTexHeight,
                                                 DDPIXELFORMAT *outPixelFormat,
                                                 float *outTexUScale,
                                                 float *outTexVScale,
                                                 float *outTexUHalfPixel,
                                                 float *outTexVHalfPixel,
                                                 int32_t *outBufferSize,
                                                 struct d3d_texture *tex)
{
    struct d3d_texture *srcTex;
    uint16_t texFormat;
    unsigned int formatIndex;
    uint16_t widthRemain;
    char widthLog2;
    uint16_t heightRemain;
    char heightLog2;
    DWORD minWidth;
    uint16_t clampedWidth;
    uint16_t texHeight;
    float texHeightF;
    float aspect;
    float maxAspect;
    uint16_t limitedHeight;
    DWORD pfFlags;
    float uScale;
    float vScale;
    float uHalfTexel;
    float vHalfTexel;
    DDPIXELFORMAT *result;

    srcTex = tex;
    texFormat = tex->format;
    /* class > 5: the descriptor's own bytes at +0x0C (texUScale) are used
     * as the pixel format */
    result = (DDPIXELFORMAT *)(void *)srcTex->texUScale;
    switch ( texFormat & 0xF )
    {
        case 0:
            /* format class (low nibble) + flag bits pick one of the 12 d3d
             * format indices that d3d_InitTextures_573190 stored in
             * hal_FormatPreferenceTable_6D022C.data[192..203] */
            if ( (texFormat & 0xC000u) != 0 )
                formatIndex = hal_FormatPreferenceTable_6D022C.data[195];
            else
                formatIndex = hal_FormatPreferenceTable_6D022C.data[200];
            goto selected;
        case 1:
            if ( (texFormat & 0xC000u) != 0 )
                formatIndex = hal_FormatPreferenceTable_6D022C.data[199];
            else
                formatIndex = hal_FormatPreferenceTable_6D022C.data[194];
            goto selected;
        case 2:
            if ( (texFormat & 0xC00) != 0 )
                formatIndex = hal_FormatPreferenceTable_6D022C.data[203];
            else
                formatIndex = hal_FormatPreferenceTable_6D022C.data[197];
            goto selected;
        case 3:
            if ( (texFormat & 0x8000u) == 0 )
                formatIndex = hal_FormatPreferenceTable_6D022C.data[196];
            else
                formatIndex = hal_FormatPreferenceTable_6D022C.data[202];
            goto selected;
        case 4:
            if ( (texFormat & 0xEC00u) != 0 )
                formatIndex = hal_FormatPreferenceTable_6D022C.data[193];
            else
                formatIndex = hal_FormatPreferenceTable_6D022C.data[201];
            goto selected;
        case 5:
            formatIndex = hal_FormatPreferenceTable_6D022C.data[198];
            if ( (texFormat & 0xEC00u) == 0 )
                formatIndex = hal_FormatPreferenceTable_6D022C.data[192];
selected:
            result = &d3d_TextureFormats_72DCE0[formatIndex].pixelFormat;
            break;
        default:
            break;
    }
    memcpy(outPixelFormat, result, sizeof(DDPIXELFORMAT)); /* 32-byte DDPIXELFORMAT into the caller's DDSURFACEDESC2 */
    widthRemain = srcTex->srcWidth - 1; /* round width and height up to a power of two (bit length of size - 1) */
    widthLog2 = 0;
    if ( srcTex->srcWidth != 1 )
    {
        do
        {
            ++widthLog2;
            widthRemain >>= 1;
        }
        while ( widthRemain );
    }
    heightRemain = srcTex->srcHeight - 1;
    heightLog2 = 0;
    if ( srcTex->srcHeight != 1 )
    {
        do
        {
            ++heightLog2;
            heightRemain >>= 1;
        }
        while ( heightRemain );
    }
    *outTexWidth = (uint16_t)(1 << widthLog2);
    *outTexHeight = (uint16_t)(1 << heightLog2);
    /* device minimum raised to 16 and written back to d3d_HalDevCaps_73A528,
     * then the size is raised to the minimum */
    minWidth = d3d_HalDevCaps_73A528.dwMinTextureWidth;
    if ( d3d_HalDevCaps_73A528.dwMinTextureWidth < 0x10 )
    {
        minWidth = 16;
        d3d_HalDevCaps_73A528.dwMinTextureWidth = 16;
    }
    if ( d3d_HalDevCaps_73A528.dwMinTextureHeight < 0x10 )
        d3d_HalDevCaps_73A528.dwMinTextureHeight = 16;
    clampedWidth = *outTexWidth;
    if ( *outTexWidth < minWidth )
        clampedWidth = (uint16_t)minWidth;
    *outTexWidth = clampedWidth;
    texHeight = *outTexHeight;
    if ( *outTexHeight < d3d_HalDevCaps_73A528.dwMinTextureHeight )
        texHeight = (uint16_t)d3d_HalDevCaps_73A528.dwMinTextureHeight;
    *outTexHeight = texHeight;
    if ( (d3d_HalDevCaps_73A528.dpcTriCaps.dwTextureCaps & D3DPTEXTURECAPS_SQUAREONLY) != 0 )
    {
        if ( *outTexWidth != texHeight )
        {
            if ( *outTexWidth >= texHeight )
                *outTexHeight = *outTexWidth;
            else
                *outTexWidth = texHeight; /* the smaller side grows to the larger one */
        }
    }
    else if ( d3d_HalDevCaps_73A528.dwMaxTextureAspectRatio )
    {
        /* if w/h > dwMaxTextureAspectRatio (false for NaN), height =
         * ftol(w/h / maxAspect * h), truncated */
        texHeightF = (float)texHeight;
        aspect = (float)*outTexWidth / texHeightF;
        maxAspect = (float)d3d_HalDevCaps_73A528.dwMaxTextureAspectRatio;
        if ( aspect > maxAspect )
        {
            limitedHeight = (uint16_t)(int)(aspect / maxAspect * texHeightF);
            *outTexHeight = limitedHeight;
            if ( limitedHeight > d3d_HalDevCaps_73A528.dwMaxTextureHeight )
                _assert(IH_LTEQ_D3D_HAL_CAPS_DWMAXTEXTUREHEIGHT_63B344, D3D_TEXTURE_C_63B280, 594);
        }
    }
    if ( d3d_HalDevCaps_73A528.dwMaxTextureWidth && d3d_HalDevCaps_73A528.dwMaxTextureHeight )
    {
        if ( *outTexWidth > d3d_HalDevCaps_73A528.dwMaxTextureWidth )
            _assert(IW_LTEQ_D3D_HAL_CAPS_DWMAXTEXTUREWIDTH_63B320, D3D_TEXTURE_C_63B280, 603);
        if ( *outTexHeight > d3d_HalDevCaps_73A528.dwMaxTextureHeight )
            _assert(IH_LTEQ_D3D_HAL_CAPS_DWMAXTEXTUREHEIGHT_63B344, D3D_TEXTURE_C_63B280, 604);
    }
    /* selected pixelFormat.dwFlags: DDPF_PALETTEINDEXED4 -> w*h/2 (signed
     * div), DDPF_PALETTEINDEXED8 -> w*h, otherwise w*h*dwRGBBitCount >> 3 */
    pfFlags = result->dwFlags;
    if ( (pfFlags & DDPF_PALETTEINDEXED4) != 0 )
        *outBufferSize = *outTexHeight * *outTexWidth / 2;
    else if ( (pfFlags & DDPF_PALETTEINDEXED8) != 0 )
        *outBufferSize = *outTexHeight * *outTexWidth;
    else
        *outBufferSize = (int32_t)((*outTexHeight * (unsigned int)*outTexWidth
                                    * result->dwRGBBitCount) >> 3);
    switch ( d3d_DeviceQuirks_73A788 )
    {
        case 0u:
        case 1u:
            /* modes 0 and 1: both variants = (src - 1) / tex scale and
             * 0.5f / (src - 1) half texel */
            uScale = (float)(srcTex->srcWidth - 1) / (float)*outTexWidth;
            outTexUScale[1] = uScale;
            *outTexUScale = uScale;
            vScale = (float)(srcTex->srcHeight - 1) / (float)*outTexHeight;
            outTexVScale[1] = vScale;
            *outTexVScale = vScale;
            uHalfTexel = 0.5f / (float)(srcTex->srcWidth - 1);
            outTexUHalfPixel[1] = uHalfTexel;
            *outTexUHalfPixel = uHalfTexel;
            vHalfTexel = 0.5f / (float)(srcTex->srcHeight - 1);
            outTexVHalfPixel[1] = vHalfTexel;
            *outTexVHalfPixel = vHalfTexel;
            break;
        case 2u:
        {
            /* LOWORD(HighPart) = version, HIWORD(LowPart) = sub-version,
             * signed compares */
            int16_t driverVersion = (int16_t)d3d_DeviceIdentifier_72B5A0.liDriverVersion.u.HighPart;
            int16_t driverSubVersion = (int16_t)(d3d_DeviceIdentifier_72B5A0.liDriverVersion.u.LowPart >> 16);

            /* mode 2 (Riva 128): variant [1] standard */
            outTexUScale[1] = (float)(srcTex->srcWidth - 1) / (float)*outTexWidth;
            outTexVScale[1] = (float)(srcTex->srcHeight - 1) / (float)*outTexHeight;
            outTexUHalfPixel[1] = 0.5f / (float)(srcTex->srcWidth - 1);
            outTexVHalfPixel[1] = 0.5f / (float)(srcTex->srcHeight - 1);
            if ( driverVersion > 10 || (driverVersion == 10 && driverSubVersion >= 1) )
            {
                /* newer driver: variant [0] = variant [1], copied as integer dwords */
                memcpy(outTexUScale, &outTexUScale[1], sizeof(float));
                memcpy(outTexVScale, &outTexVScale[1], sizeof(float));
                memcpy(outTexUHalfPixel, &outTexUHalfPixel[1], sizeof(float));
                memcpy(outTexVHalfPixel, &outTexVHalfPixel[1], sizeof(float));
            }
            else
            {
                /* driver older than 10.1: variant [0] has no half-texel offset */
                *outTexUScale = (float)(srcTex->srcWidth - 1) / (float)*outTexWidth;
                *outTexVScale = (float)(srcTex->srcHeight - 1) / (float)*outTexHeight;
                *outTexUHalfPixel = 0.0f;
                *outTexVHalfPixel = 0.0f;
            }
            break;
        }
        case 3u:
            /* mode 3 (Rendition): variant [0] has U half texel 0 and the
             * standard V half texel; variant [1] standard */
            *outTexUScale = (float)(srcTex->srcWidth - 1) / (float)*outTexWidth;
            *outTexVScale = (float)(srcTex->srcHeight - 1) / (float)*outTexHeight;
            *outTexUHalfPixel = 0.0f;
            *outTexVHalfPixel = 0.5f / (float)(srcTex->srcHeight - 1);
            outTexUScale[1] = (float)(srcTex->srcWidth - 1) / (float)*outTexWidth;
            outTexVScale[1] = (float)(srcTex->srcHeight - 1) / (float)*outTexHeight;
            outTexUHalfPixel[1] = 0.5f / (float)(srcTex->srcWidth - 1);
            outTexVHalfPixel[1] = 0.5f / (float)(srcTex->srcHeight - 1);
            break;
        default:
            break;
    }
    return result; /* stored by the caller as d3d_texture::pixelFormat */
}

/** @brief Returns the IDirectDrawPalette of a palette slot.
 *  Original: d3d_texture.c */
IDirectDrawPalette *__fastcall d3d_GetPalette_572E20(uint16_t slot)
{
    return d3d_PaletteSlots_734500[slot].ddPalette;
}

/** @brief Returns the source (not power-of-two) size of a D3D texture. */
void __fastcall d3d_GetTexSize_572E40(uint16_t textureIndex,
                                      uint16_t *outWidth,
                                      uint16_t *outHeight)
{
    struct d3d_texture **texSlot;

    texSlot = &d3d_Textures_72BCC0[textureIndex];
    if ( *texSlot )
    {
        *outWidth = (*texSlot)->srcWidth;
        *outHeight = (*texSlot)->srcHeight;
    }
    else
    {
        *outHeight = 0;
        *outWidth = 0;
    }
}

/** @brief Tests whether a D3D texture has exactly the given HAL format word. */
bool __fastcall d3d_CheckTexFormat_572E80(uint16_t textureIndex, uint16_t format)
{
    struct d3d_texture *tex;

    tex = d3d_Textures_72BCC0[textureIndex];
    return tex && tex->format == format;
}

/** @brief Fills the HAL texture-update descriptor for a D3D texture. */
void __fastcall d3d_PrepareTextureUpload_572EA0(uint16_t textureIndex,
                                                struct hal_texture_update_state *state)
{
    int byteSize;
    uint16_t paletteSlot;

    byteSize = d3d_Textures_72BCC0[textureIndex]->bufferSize;
    state->reserved = textureIndex; /* backend texture index, read back by d3d_UploadTextureData_572F10 */
    state->byteSize = byteSize;
    memcpy(state->paletteDescriptor, d3d_Textures_72BCC0[textureIndex]->colorKey, 4); /* unaligned dword: the colour key */
    state->formatFlags = d3d_Textures_72BCC0[textureIndex]->format;
    paletteSlot = (uint16_t)d3d_Textures_72BCC0[textureIndex]->paletteSlot;
    if ( paletteSlot != 0xFFFF )
        state->byteSize += 3 * d3d_PaletteSlots_734500[paletteSlot].entryCount; /* the upload buffer carries the RGB24 palette after the texels */
    state->flagsByte = 0; /* hal_UploadTextureData_569D80 does not free the buffer afterwards */
}

/** @brief Copies new texel (and palette) data into a resident D3D texture. */
void __fastcall d3d_UploadTextureData_572F10(struct hal_texture_update_state *state,
                                             char *srcData)
{
    struct d3d_texture **texSlot;
    struct d3d_texture *tex;
    uint16_t paletteSlot;
    unsigned int byteSize;
    HRESULT lockResult;
    HRESULT unlockResult;
    HRESULT error;
    const char *errorWhat;
    uint16_t texPaletteSlot;
    void *slotPaletteData;
    unsigned int paletteBytes;
    DDSURFACEDESC2 surfaceDesc;

    texSlot = &d3d_Textures_72BCC0[(uint16_t)state->reserved];
    tex = *texSlot;
    paletteSlot = (uint16_t)(*texSlot)->paletteSlot;
    if ( paletteSlot == 0xFFFF )
        byteSize = (unsigned int)state->byteSize;
    else
        byteSize = state->byteSize - 3 * d3d_PaletteSlots_734500[paletteSlot].entryCount; /* texel bytes = byte count minus the appended RGB24 palette */
    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize = 124;
    lockResult = tex->surface->lpVtbl->Lock(tex->surface, NULL, &surfaceDesc, 33, NULL); /* DDLOCK_WAIT | DDLOCK_WRITEONLY */
    if ( lockResult )
    {
        error = lockResult;
        errorWhat = TEXANIM_LOCK_63B36C;
    }
    else
    {
        memcpy(surfaceDesc.lpSurface, srcData, byteSize); /* flat copy: the source must already be in surface format */
        unlockResult = (*texSlot)->surface->lpVtbl->Unlock((*texSlot)->surface, NULL);
        if ( !unlockResult )
            goto refresh_palette;
        error = unlockResult;
        errorWhat = TEXANIM_UNLOCK_63B37C;
    }
    d3d_LogError_577AF0(errorWhat, error);
refresh_palette:
    texPaletteSlot = (uint16_t)(*texSlot)->paletteSlot; /* palette refresh runs even when Lock or Unlock failed */
    if ( texPaletteSlot != 0xFFFF )
    {
        paletteBytes = 3 * d3d_PaletteSlots_734500[texPaletteSlot].entryCount;
        slotPaletteData = d3d_GetPaletteData_571F50(texPaletteSlot);
        memcpy(slotPaletteData, &srcData[byteSize], paletteBytes);
        d3d_SetPaletteEntries_571FB0(texPaletteSlot, d3d_PaletteSlots_734500[texPaletteSlot].entryCount);
    }
}

/** @brief Splits a DirectDraw channel bit mask into shift and width. */
void __fastcall d3d_ExtractBitInfo_573010(uint8_t *outShift, uint8_t *outBits, unsigned int mask)
{
    unsigned int bit;
    uint8_t bitPos;

    *outShift = 0; /* shift = index of the lowest set bit, counted up to 32 */
    for ( bit = 1; (bit & mask) == 0; ++*outShift )
    {
        if ( *outShift >= 0x20u )
            break;
        bit *= 2;
    }
    if ( *outShift == 32 )
    {
        *outShift = 0; /* mask == 0: no channel */
        *outBits = 0;
    }
    else
    {
        for ( bitPos = *outShift; (bit & mask) != 0; ++bitPos )
        {
            if ( bitPos >= 0x20u )
                break;
            bit *= 2;
        }
        *outBits = (uint8_t)(bitPos - *outShift); /* length of the run of set bits starting at shift */
    }
}

/** @brief Describes the D3D pixel format of a resident texture in HAL terms. */
void __fastcall d3d_GetTexturePixelFormat_573070(uint16_t textureIndex,
                                                 struct hal_pixel_format_info *formatInfo)
{
    struct d3d_texture *tex;
    DDPIXELFORMAT *pixelFormat;
    DWORD pfFlags;
    uint8_t lumBitCount;
    uint8_t lumBits;
    uint8_t lumShift;
    uint8_t rgbBitCount;

    tex = d3d_Textures_72BCC0[textureIndex];
    pixelFormat = tex->pixelFormat;
    pfFlags = pixelFormat->dwFlags;
    if ( (pfFlags & DDPF_PALETTEINDEXED4) != 0 )
    {
        formatInfo->bpp = 4;
        formatInfo->type = 1;
    }
    else if ( (pfFlags & DDPF_PALETTEINDEXED8) != 0 )
    {
        formatInfo->bpp = 8;
        formatInfo->type = 2;
    }
    else if ( (pfFlags & DDPF_LUMINANCE) != 0 )
    {
        lumBitCount = (uint8_t)pixelFormat->dwLuminanceBitCount;
        formatInfo->type = 8;
        formatInfo->bpp = lumBitCount;
        d3d_ExtractBitInfo_573010(&formatInfo->gShift, &formatInfo->gBits,
                                  tex->pixelFormat->dwLuminanceBitMask);
        d3d_ExtractBitInfo_573010(&formatInfo->aShift, &formatInfo->aBits,
                                  tex->pixelFormat->dwLuminanceAlphaBitMask);
        lumBits = formatInfo->gBits; /* luminance is replicated into R and B */
        lumShift = formatInfo->gShift;
        formatInfo->bBits = lumBits;
        formatInfo->rBits = lumBits;
        formatInfo->bShift = lumShift;
        formatInfo->rShift = lumShift;
    }
    else
    {
        rgbBitCount = (uint8_t)pixelFormat->dwRGBBitCount; /* DDPF_RGB (any other format) -> HAL type 4 */
        formatInfo->type = 4;
        formatInfo->bpp = rgbBitCount;
        d3d_ExtractBitInfo_573010(&formatInfo->rShift, &formatInfo->rBits, tex->pixelFormat->dwRBitMask);
        d3d_ExtractBitInfo_573010(&formatInfo->gShift, &formatInfo->gBits, tex->pixelFormat->dwGBitMask);
        d3d_ExtractBitInfo_573010(&formatInfo->bShift, &formatInfo->bBits, tex->pixelFormat->dwBBitMask);
        d3d_ExtractBitInfo_573010(&formatInfo->aShift, &formatInfo->aBits, tex->pixelFormat->dwRGBAlphaBitMask);
    }
}

/** @brief Returns the HAL format word of a D3D texture. */
uint16_t __fastcall d3d_GetTextureFormat_573160(uint16_t textureIndex)
{
    return d3d_Textures_72BCC0[textureIndex]->format;
}

/** @brief Returns whether the D3D device supports the alpha test. */
char d3d_GetAlphaTestSupported_573180(void)
{
    return d3d_AlphaTestSupported_73A786;
}

/** @brief Resets the D3D texture tables and maps the HAL texture classes to device formats.
 *  Original: d3d_texture.c */
void d3d_InitTextures_573190(void)
{
    struct d3d_palette_slot *paletteSlot;
    int pal4BestScore;
    int rgb5551Index;
    struct d3d_texture_format *rgb5551Entry;
    uint16_t rgb5551Class;
    int rgba5558Index;
    struct d3d_texture_format *rgba5558Entry;
    int rgb888Index;
    struct d3d_texture_format *rgb888Entry;
    uint16_t rgb888Class;
    int rgba8888Index;
    struct d3d_texture_format *rgba8888Entry;
    int pal4Index;
    struct d3d_texture_format *pal4Entry;
    uint16_t pal4Class;
    int pal4Score;
    unsigned int alphaBest;
    int alphaBestScore;
    int alphaIndex;
    struct d3d_texture_format *alphaEntry;
    int alphaScore;
    unsigned int pal8Best;
    int pal8BestScore;
    int pal8Index;
    struct d3d_texture_format *pal8Entry;
    uint16_t pal8Class;
    int pal8Score;
    unsigned int lum4Best;
    int lum4BestScore;
    int lum4Index;
    struct d3d_texture_format *lum4Entry;
    uint16_t lum4Class;
    int lum4Score;
    unsigned int lumAlpha4Best;
    int lumAlpha4BestScore;
    int lumAlpha4Index;
    struct d3d_texture_format *lumAlpha4Entry;
    uint16_t lumAlpha4Class;
    int lumAlpha4Score;
    int lum8Index;
    struct d3d_texture_format *lum8Entry;
    uint16_t lum8Class;
    int lum8Score;
    int lumAlpha8Index;
    struct d3d_texture_format *lumAlpha8Entry;
    uint16_t lumAlpha8Class;
    int lumAlpha8Score;
    uint32_t bestIndex;
    int bestScore;
    int bestMaxError;
    int formatCount;

    memset(d3d_Textures_72BCC0, 0, sizeof(d3d_Textures_72BCC0));
    paletteSlot = d3d_PaletteSlots_734500; /* only each slot's data pointer is cleared */
    do
    {
        paletteSlot->data = NULL;
        ++paletteSlot;
    }
    while ( paletteSlot < &d3d_PaletteSlots_734500[2048] );
    d3d_DetectDeviceQuirks_5739F0();
    d3d_TextureFormatCount_72DFA0 = 0;
    d3d_D3DDevice_73A524->lpVtbl->EnumTextureFormats(
        d3d_D3DDevice_73A524,
        (LPD3DENUMPIXELFORMATSCALLBACK)d3d_EnumTextureFormatsCallback_573A40,
        NULL);

    /* data[197]: RGB (class 2/3), target 5:5:5 + 1 alpha bit */
    pal4BestScore = 256;
    rgb5551Index = 0;
    bestIndex = 0xFFFF;
    bestScore = 256;
    bestMaxError = 256;
    if ( d3d_TextureFormatCount_72DFA0 )
    {
        rgb5551Entry = d3d_TextureFormats_72DCE0;
        do
        {
            rgb5551Class = rgb5551Entry->kind & 0xF;
            if ( rgb5551Class == 2 || rgb5551Class == 3 )
                d3d_ScoreFormatMatch_573BF0(&bestIndex, &bestScore, &bestMaxError, rgb5551Index, 5u, 5u, 5u, 1u);
            ++rgb5551Index;
            ++rgb5551Entry;
        }
        while ( rgb5551Index < d3d_TextureFormatCount_72DFA0 );
    }
    if ( bestIndex == 0xFFFF )
        _assert(MINI_NEQ_0XFFFF_63B38C, D3D_TEXTURE_C_63B280, 1586);
    rgba5558Index = 0;
    hal_FormatPreferenceTable_6D022C.data[197] = bestIndex;

    /* data[203]: RGB with alpha, target 5:5:5:8 */
    bestIndex = 0xFFFF;
    bestScore = 256;
    bestMaxError = 256;
    if ( d3d_TextureFormatCount_72DFA0 )
    {
        rgba5558Entry = d3d_TextureFormats_72DCE0;
        do
        {
            if ( ((rgba5558Entry->kind & 0xF) == 2 || (rgba5558Entry->kind & 0xF) == 3)
              && (rgba5558Entry->kind & 0x8000u) != 0 )
            {
                d3d_ScoreFormatMatch_573BF0(&bestIndex, &bestScore, &bestMaxError, rgba5558Index, 5u, 5u, 5u, 8u);
            }
            ++rgba5558Index;
            ++rgba5558Entry;
        }
        while ( rgba5558Index < d3d_TextureFormatCount_72DFA0 );
    }
    if ( bestIndex == 0xFFFF )
        _assert(MINI_NEQ_0XFFFF_63B38C, D3D_TEXTURE_C_63B280, 1616);
    rgb888Index = 0;
    hal_FormatPreferenceTable_6D022C.data[203] = bestIndex;

    /* data[196]: RGB, target 8:8:8, alpha ignored */
    bestIndex = 0xFFFF;
    bestScore = 256;
    bestMaxError = 256;
    if ( d3d_TextureFormatCount_72DFA0 )
    {
        rgb888Entry = d3d_TextureFormats_72DCE0;
        do
        {
            rgb888Class = rgb888Entry->kind & 0xF;
            if ( rgb888Class == 2 || rgb888Class == 3 )
                d3d_ScoreFormatMatch_573BF0(&bestIndex, &bestScore, &bestMaxError, rgb888Index, 8u, 8u, 8u, 0);
            ++rgb888Index;
            ++rgb888Entry;
        }
        while ( rgb888Index < d3d_TextureFormatCount_72DFA0 );
    }
    if ( bestIndex == 0xFFFF )
        _assert(MINI_NEQ_0XFFFF_63B38C, D3D_TEXTURE_C_63B280, 1643);
    rgba8888Index = 0;
    hal_FormatPreferenceTable_6D022C.data[196] = bestIndex;

    /* data[202]: RGB with alpha, target 8:8:8:8 */
    bestIndex = 0xFFFF;
    bestScore = 256;
    bestMaxError = 256;
    if ( d3d_TextureFormatCount_72DFA0 )
    {
        rgba8888Entry = d3d_TextureFormats_72DCE0;
        do
        {
            if ( ((rgba8888Entry->kind & 0xF) == 2 || (rgba8888Entry->kind & 0xF) == 3)
              && (rgba8888Entry->kind & 0x8000u) != 0 )
            {
                d3d_ScoreFormatMatch_573BF0(&bestIndex, &bestScore, &bestMaxError, rgba8888Index, 8u, 8u, 8u, 8u);
            }
            ++rgba8888Index;
            ++rgba8888Entry;
        }
        while ( rgba8888Index < d3d_TextureFormatCount_72DFA0 );
    }
    if ( bestIndex == 0xFFFF )
        _assert(MINI_NEQ_0XFFFF_63B38C, D3D_TEXTURE_C_63B280, 1672);
    hal_FormatPreferenceTable_6D022C.data[202] = bestIndex;

    /* data[200]: paletted (class 0/1) or RGB with +32 penalty, target
     * 8:8:8. Paletted classes are scored on the R/G/B bit bytes of their
     * slot (never set by the callback); an equal score is taken only for
     * class 0. */
    bestIndex = 0xFFFF;
    pal4Index = 0;
    bestScore = 256;
    formatCount = d3d_TextureFormatCount_72DFA0;
    if ( d3d_TextureFormatCount_72DFA0 )
    {
        pal4Entry = d3d_TextureFormats_72DCE0;
        do
        {
            pal4Class = pal4Entry->kind & 0xF;
            if ( pal4Class == 2 || pal4Class == 3 )
            {
                pal4Score = abs(pal4Entry->gBits - 8) + abs(pal4Entry->bBits - 8)
                          + abs(pal4Entry->rBits - 8) + 32;
                if ( pal4Score < pal4BestScore )
                {
                    bestIndex = (uint32_t)pal4Index;
                    pal4BestScore = pal4Score;
                }
            }
            else if ( pal4Class <= 1u )
            {
                pal4Score = abs(pal4Entry->rBits - 8)
                          + abs(pal4Entry->gBits - 8) + abs(pal4Entry->bBits - 8);
                if ( pal4Score <= pal4BestScore && (pal4Score != pal4BestScore || !pal4Class) )
                {
                    bestIndex = (uint32_t)pal4Index;
                    pal4BestScore = pal4Score;
                }
            }
            ++pal4Index;
            ++pal4Entry;
        }
        while ( pal4Index < formatCount );
        bestScore = pal4BestScore;
    }
    if ( bestIndex == 0xFFFF )
        _assert(MINI_NEQ_0XFFFF_63B38C, D3D_TEXTURE_C_63B280, 1728);
    alphaBest = 0xFFFF;
    alphaBestScore = 256;
    alphaIndex = 0;
    hal_FormatPreferenceTable_6D022C.data[200] = bestIndex;

    /* data[199] and data[195]: RGB with alpha, error sum against 8:8:8:8,
     * strict < (first equal wins) */
    bestIndex = 0xFFFF;
    bestScore = 256;
    formatCount = d3d_TextureFormatCount_72DFA0;
    if ( d3d_TextureFormatCount_72DFA0 )
    {
        alphaEntry = d3d_TextureFormats_72DCE0;
        do
        {
            if ( ((alphaEntry->kind & 0xF) == 2 || (alphaEntry->kind & 0xF) == 3)
              && (alphaEntry->kind & 0x8000u) != 0 )
            {
                alphaScore = abs(alphaEntry->rBits - 8) + abs(alphaEntry->gBits - 8)
                           + abs(alphaEntry->bBits - 8) + abs(alphaEntry->aBits - 8);
                if ( alphaScore < alphaBestScore )
                {
                    alphaBest = (unsigned int)alphaIndex;
                    alphaBestScore = alphaScore;
                }
            }
            ++alphaIndex;
            ++alphaEntry;
        }
        while ( alphaIndex < formatCount );
        bestScore = alphaBestScore;
        bestIndex = alphaBest;
    }
    if ( alphaBest == 0xFFFF )
    {
        _assert(MINI_NEQ_0XFFFF_63B38C, D3D_TEXTURE_C_63B280, 1760);
        alphaBest = bestIndex;
    }
    hal_FormatPreferenceTable_6D022C.data[199] = alphaBest;
    hal_FormatPreferenceTable_6D022C.data[195] = alphaBest;

    /* data[194]: PAL8 (class 1) or RGB with +32 penalty, target 8:8:8 */
    pal8Best = 0xFFFF;
    pal8BestScore = 256;
    pal8Index = 0;
    bestIndex = 0xFFFF;
    bestScore = 256;
    bestMaxError = 256;
    formatCount = d3d_TextureFormatCount_72DFA0;
    if ( d3d_TextureFormatCount_72DFA0 )
    {
        pal8Entry = d3d_TextureFormats_72DCE0;
        do
        {
            pal8Class = pal8Entry->kind & 0xF;
            if ( pal8Class == 2 || pal8Class == 3 )
            {
                pal8Score = abs(pal8Entry->gBits - 8) + abs(pal8Entry->bBits - 8)
                          + abs(pal8Entry->rBits - 8) + 32;
                if ( pal8Score < pal8BestScore )
                {
                    pal8Best = (unsigned int)pal8Index;
                    pal8BestScore = pal8Score;
                }
            }
            else if ( pal8Class == 1 )
            {
                pal8Score = abs(pal8Entry->rBits - 8)
                          + abs(pal8Entry->gBits - 8) + abs(pal8Entry->bBits - 8);
                if ( pal8Score < pal8BestScore )
                {
                    pal8Best = (unsigned int)pal8Index;
                    pal8BestScore = pal8Score;
                }
            }
            ++pal8Index;
            ++pal8Entry;
        }
        while ( pal8Index < formatCount );
        bestScore = pal8BestScore;
        bestIndex = pal8Best;
    }
    if ( pal8Best == 0xFFFF )
    {
        _assert(MINI_NEQ_0XFFFF_63B38C, D3D_TEXTURE_C_63B280, 1805);
        pal8Best = bestIndex;
    }
    lum4Best = 0xFFFF;
    lum4BestScore = 256;
    lum4Index = 0;
    hal_FormatPreferenceTable_6D022C.data[194] = pal8Best;

    /* data[201]: luminance class 5 |L-4|, or RGB +32 scored 2*|G-4| + |B-4| */
    bestIndex = 0xFFFF;
    bestScore = 256;
    bestMaxError = 256;
    formatCount = d3d_TextureFormatCount_72DFA0;
    if ( d3d_TextureFormatCount_72DFA0 )
    {
        lum4Entry = d3d_TextureFormats_72DCE0;
        do
        {
            lum4Class = lum4Entry->kind & 0xF;
            if ( lum4Class == 2 || lum4Class == 3 )
            {
                lum4Score = abs(lum4Entry->bBits - 4) + 2 * abs(lum4Entry->gBits - 4) + 32;
                if ( lum4Score < lum4BestScore )
                {
                    lum4Best = (unsigned int)lum4Index;
                    lum4BestScore = lum4Score;
                }
            }
            else if ( lum4Class == 5 )
            {
                lum4Score = abs(lum4Entry->gBits - 4);
                if ( lum4Score < lum4BestScore )
                {
                    lum4Best = (unsigned int)lum4Index;
                    lum4BestScore = lum4Score;
                }
            }
            ++lum4Index;
            ++lum4Entry;
        }
        while ( lum4Index < formatCount );
        bestScore = lum4BestScore;
        bestIndex = lum4Best;
    }
    if ( lum4Best == 0xFFFF )
    {
        _assert(MINI_NEQ_0XFFFF_63B38C, D3D_TEXTURE_C_63B280, 1850);
        lum4Best = bestIndex;
    }
    hal_FormatPreferenceTable_6D022C.data[201] = lum4Best;

    /* data[193]: luminance with alpha |L-4| + |A-4|, or RGB with alpha +32
     * scored |A-4| + 2*|G-4| + |B-4| */
    lumAlpha4Best = 0xFFFF;
    lumAlpha4BestScore = 256;
    lumAlpha4Index = 0;
    bestIndex = 0xFFFF;
    bestScore = 256;
    bestMaxError = 256;
    formatCount = d3d_TextureFormatCount_72DFA0;
    if ( d3d_TextureFormatCount_72DFA0 )
    {
        lumAlpha4Entry = d3d_TextureFormats_72DCE0;
        do
        {
            if ( (lumAlpha4Entry->kind & 0x8000u) != 0 )
            {
                lumAlpha4Class = lumAlpha4Entry->kind & 0xF;
                if ( lumAlpha4Class == 2 || lumAlpha4Class == 3 )
                {
                    lumAlpha4Score = abs(lumAlpha4Entry->bBits - 4)
                                   + abs(lumAlpha4Entry->aBits - 4)
                                   + 2 * abs(lumAlpha4Entry->gBits - 4) + 32;
                    if ( lumAlpha4Score < lumAlpha4BestScore )
                    {
                        lumAlpha4Best = (unsigned int)lumAlpha4Index;
                        lumAlpha4BestScore = lumAlpha4Score;
                    }
                }
                else if ( lumAlpha4Class == 5 )
                {
                    lumAlpha4Score = abs(lumAlpha4Entry->gBits - 4) + abs(lumAlpha4Entry->aBits - 4);
                    if ( lumAlpha4Score < lumAlpha4BestScore )
                    {
                        lumAlpha4Best = (unsigned int)lumAlpha4Index;
                        lumAlpha4BestScore = lumAlpha4Score;
                    }
                }
            }
            ++lumAlpha4Index;
            ++lumAlpha4Entry;
        }
        while ( lumAlpha4Index < formatCount );
        bestScore = lumAlpha4BestScore;
        bestIndex = lumAlpha4Best;
    }
    if ( lumAlpha4Best == 0xFFFF )
    {
        _assert(MINI_NEQ_0XFFFF_63B38C, D3D_TEXTURE_C_63B280, 1898);
        lumAlpha4Best = bestIndex;
    }
    lum8Index = 0;
    bestScore = 256;
    bestMaxError = 256;
    hal_FormatPreferenceTable_6D022C.data[193] = lumAlpha4Best;

    /* data[192]: luminance |L-8| (also seeds bestMaxError), or RGB 8:8:8
     * via d3d_ScoreFormatMatch_573BF0 */
    bestIndex = 0xFFFF;
    if ( d3d_TextureFormatCount_72DFA0 )
    {
        lum8Entry = d3d_TextureFormats_72DCE0;
        do
        {
            lum8Class = lum8Entry->kind & 0xF;
            if ( lum8Class == 2 || lum8Class == 3 )
            {
                d3d_ScoreFormatMatch_573BF0(&bestIndex, &bestScore, &bestMaxError, lum8Index, 8u, 8u, 8u, 0);
            }
            else if ( lum8Class == 5 )
            {
                lum8Score = abs(lum8Entry->gBits - 8);
                if ( lum8Score < bestScore )
                {
                    bestIndex = (uint32_t)lum8Index;
                    bestScore = lum8Score;
                    bestMaxError = lum8Score;
                }
            }
            ++lum8Index;
            ++lum8Entry;
        }
        while ( lum8Index < d3d_TextureFormatCount_72DFA0 );
    }
    if ( bestIndex == 0xFFFF )
        _assert(MINI_NEQ_0XFFFF_63B38C, D3D_TEXTURE_C_63B280, 1938);
    bestScore = 256;
    bestMaxError = 256;
    lumAlpha8Index = 0;
    hal_FormatPreferenceTable_6D022C.data[192] = bestIndex;

    /* data[198]: luminance with alpha |L-8| + |A-8|, or RGB 8:8:8:8 */
    bestIndex = 0xFFFF;
    if ( d3d_TextureFormatCount_72DFA0 )
    {
        lumAlpha8Entry = d3d_TextureFormats_72DCE0;
        do
        {
            if ( (lumAlpha8Entry->kind & 0x8000u) != 0 )
            {
                lumAlpha8Class = lumAlpha8Entry->kind & 0xF;
                if ( lumAlpha8Class == 2 || lumAlpha8Class == 3 )
                {
                    d3d_ScoreFormatMatch_573BF0(&bestIndex, &bestScore, &bestMaxError, lumAlpha8Index, 8u, 8u, 8u, 8u);
                }
                else if ( lumAlpha8Class == 5 )
                {
                    lumAlpha8Score = abs(lumAlpha8Entry->gBits - 8) + abs(lumAlpha8Entry->aBits - 8);
                    if ( lumAlpha8Score < bestScore )
                    {
                        bestIndex = (uint32_t)lumAlpha8Index;
                        bestScore = lumAlpha8Score;
                        bestMaxError = lumAlpha8Score;
                    }
                }
            }
            ++lumAlpha8Index;
            ++lumAlpha8Entry;
        }
        while ( lumAlpha8Index < d3d_TextureFormatCount_72DFA0 );
    }
    if ( bestIndex == 0xFFFF )
        _assert(MINI_NEQ_0XFFFF_63B38C, D3D_TEXTURE_C_63B280, 1981);
    hal_FormatPreferenceTable_6D022C.data[198] = bestIndex;
}

/** @brief Selects the device-specific texture-coordinate mode.
 *  Original: d3d_texture.c */
void d3d_DetectDeviceQuirks_5739F0(void)
{
    int entryVendorId;
    int quirkIndex;
    struct d3d_device_quirk *entry;

    entryVendorId = d3d_DeviceQuirkTable_63B248[0].vendorId;
    quirkIndex = 0;
    d3d_DeviceQuirks_73A788 = 0;
    if ( d3d_DeviceQuirkTable_63B248[0].vendorId )
    {
        for ( entry = d3d_DeviceQuirkTable_63B248;
              (DWORD)entryVendorId != d3d_DeviceIdentifier_72B5A0.dwVendorId
              || (DWORD)entry->deviceId != d3d_DeviceIdentifier_72B5A0.dwDeviceId;
              ++entry )
        {
            entryVendorId = entry[1].vendorId; /* next 12-byte entry; vendorId 0 terminates the table */
            ++quirkIndex;
            if ( !entryVendorId )
                return;
        }
        d3d_DeviceQuirks_73A788 = d3d_DeviceQuirkTable_63B248[quirkIndex].mode; /* only the first matching row is used */
    }
}

/** @brief IDirect3DDevice3::EnumTextureFormats callback: records usable formats. */
HRESULT __stdcall d3d_EnumTextureFormatsCallback_573A40(DDPIXELFORMAT *pixelFormat, void *context)
{
    uint8_t formatCount;
    DWORD pfFlags;
    int lumIndex;
    struct d3d_texture_format *entry;
    int pal4Index;
    uint8_t pal4NewCount;
    int pal8Index;
    uint8_t pal8NewCount;
    DWORD rgbBitCount;

    (void)context;
    formatCount = d3d_TextureFormatCount_72DFA0;
    if ( d3d_TextureFormatCount_72DFA0 == 16 )
        return 0; /* D3DENUMRET_CANCEL: the 16-entry table is full */
    pfFlags = pixelFormat->dwFlags;
    if ( (pfFlags & DDPF_LUMINANCE) != 0 )
    {
        lumIndex = d3d_TextureFormatCount_72DFA0++; /* class 5: luminance bits go to the G slot, alpha to the A slot */
        entry = &d3d_TextureFormats_72DCE0[lumIndex];
        entry->kind = 5;
        d3d_ExtractBitInfo_573010(&entry->gShift, &entry->gBits, pixelFormat->dwLuminanceBitMask);
        d3d_ExtractBitInfo_573010(&entry->aShift, &entry->aBits, pixelFormat->dwLuminanceAlphaBitMask);
        if ( entry->aBits )
            entry->kind |= 0x8000u;
        memcpy(&entry->pixelFormat, pixelFormat, sizeof(entry->pixelFormat));
        return 1;
    }
    if ( (d3d_DeviceIdentifier_72B5A0.dwVendorId != 4451 || d3d_DeviceIdentifier_72B5A0.dwDeviceId != 0x2000)
      && (pfFlags & DDPF_PALETTEINDEXED4) != 0 )
    {
        /* class 0, skipped on Rendition (1163h) device 2000h; kind written as
         * one 16-bit store (flags = 0) */
        pal4Index = d3d_TextureFormatCount_72DFA0;
        pal4NewCount = (uint8_t)(d3d_TextureFormatCount_72DFA0 + 1);
        d3d_TextureFormats_72DCE0[pal4Index].kind = 0;
        memcpy(&d3d_TextureFormats_72DCE0[pal4Index].pixelFormat, pixelFormat,
               sizeof(d3d_TextureFormats_72DCE0[pal4Index].pixelFormat));
        d3d_TextureFormatCount_72DFA0 = pal4NewCount;
        return 1;
    }
    if ( (pfFlags & DDPF_PALETTEINDEXED8) != 0 )
    {
        pal8Index = d3d_TextureFormatCount_72DFA0; /* class 1 */
        pal8NewCount = (uint8_t)(d3d_TextureFormatCount_72DFA0 + 1);
        d3d_TextureFormats_72DCE0[pal8Index].kind = 1;
        memcpy(&d3d_TextureFormats_72DCE0[pal8Index].pixelFormat, pixelFormat,
               sizeof(d3d_TextureFormats_72DCE0[pal8Index].pixelFormat));
        d3d_TextureFormatCount_72DFA0 = pal8NewCount;
        return 1;
    }
    if ( (pfFlags & DDPF_RGB) != 0 )
    {
        rgbBitCount = pixelFormat->dwRGBBitCount; /* only 32-bit (class 3) and 16-bit (class 2) formats are kept */
        if ( rgbBitCount == 32 || rgbBitCount == 16 )
        {
            entry = &d3d_TextureFormats_72DCE0[d3d_TextureFormatCount_72DFA0];
            entry->kind = (rgbBitCount == 32) ? 3 : 2;
            d3d_TextureFormatCount_72DFA0 = (uint8_t)(formatCount + 1);
            d3d_ExtractBitInfo_573010(&entry->rShift, &entry->rBits, pixelFormat->dwRBitMask);
            d3d_ExtractBitInfo_573010(&entry->gShift, &entry->gBits, pixelFormat->dwGBitMask);
            d3d_ExtractBitInfo_573010(&entry->bShift, &entry->bBits, pixelFormat->dwBBitMask);
            d3d_ExtractBitInfo_573010(&entry->aShift, &entry->aBits, pixelFormat->dwRGBAlphaBitMask);
            if ( entry->aBits )
                entry->kind |= 0x8000u; /* kind bit 15 = format has an alpha channel */
            memcpy(&entry->pixelFormat, pixelFormat, sizeof(entry->pixelFormat));
        }
    }
    return 1;
}

/** @brief Scores one enumerated texture format against a target channel depth.
 *  Original: d3d_texture.c */
void __fastcall d3d_ScoreFormatMatch_573BF0(uint32_t *bestIndex,
                                            int *bestScore,
                                            int *bestMaxError,
                                            int formatIndex,
                                            uint8_t targetR,
                                            uint8_t targetG,
                                            uint8_t targetB,
                                            uint8_t targetA)
{
    int rError;
    int gError;
    int bError;
    int aError;
    int maxError;
    int totalError;

    rError = abs(d3d_TextureFormats_72DCE0[formatIndex].rBits - targetR); /* per-channel error = |format bits - target bits| */
    gError = abs(d3d_TextureFormats_72DCE0[formatIndex].gBits - targetG);
    bError = abs(d3d_TextureFormats_72DCE0[formatIndex].bBits - targetB);
    if ( targetA )
        aError = abs(d3d_TextureFormats_72DCE0[formatIndex].aBits - targetA);
    else
        aError = 0; /* targetA == 0: alpha is not scored */
    /* largest single-channel error, ties go to the later channel */
    if ( rError <= gError )
    {
        if ( gError <= bError )
            maxError = (bError > aError) ? bError : aError;
        else
            maxError = (gError > aError) ? gError : aError;
    }
    else if ( rError <= bError )
        maxError = (bError > aError) ? bError : aError;
    else
        maxError = (rError > aError) ? rError : aError;
    totalError = rError + gError + bError + aError;
    if ( totalError <= *bestScore && (totalError != *bestScore || maxError <= *bestMaxError) )
    {
        *bestIndex = (uint32_t)formatIndex; /* accept a lower sum, or an equal sum with an equal or lower max error */
        *bestScore = totalError;
        *bestMaxError = maxError;
    }
}

/** @brief Frees every D3D texture slot and every palette slot. */
void d3d_FreeAllTextures_573CE0(void)
{
    int textureIndex;
    int paletteSlot;

    for ( textureIndex = 0; textureIndex < 2048; ++textureIndex )
        d3d_FreeTexture_572460((uint16_t)textureIndex);
    for ( paletteSlot = 0; paletteSlot < 2048; ++paletteSlot )
        d3d_FreePalette_571F70((uint16_t)paletteSlot);
}
