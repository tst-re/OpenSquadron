#pragma once

/**
 * @file convert.h
 * @brief HAL pixel-format converters: texture and palette transcoders that
 *        write the layout a backend asked for.
 *
 * These converters do not dispatch through @c hal_backend_vtable. They are
 * pure pixel-data transforms called by both the D3D texture path
 * (@c d3d_ConvertPixels_571210) and the Glide texture path. Some serve only
 * one of the two; the comment of each function says so.
 *
 * Class names in the converter names follow the source texel layout: I4 and
 * I8 (intensity), IA44 and IA88 (intensity + alpha), Pal4bpp and Pal8bpp
 * (palette indices; also named CI4 and CI8), ARGB1555, RGB24 and
 * RGBA32 (direct colour). The destination layout follows the underscore:
 * Lum8 (8-bit luminance, optionally with a second alpha byte), LumAlpha4,
 * Lum4 (4-bit luminance), 16bpp and 32bpp (caller-described bitfields) or
 * palette indices, with an alpha byte where the name says so.
 *
 * @c hal_InvertAlphaOnConv_6D26FC is set by @c hal_SetInvertAlphaOnConv_57C8D0
 * from the D3D device state. Converters that read it invert only the alpha
 * texels they name; colour-key alpha and blend-plane alpha are never
 * inverted, and @c hal_ConvI8_Lum8_57E200 does not read the flag.
 */

#include <stdint.h>

#include "hal/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Stores the alpha inversion flag read by the texture converters.
 * @param invertAlpha Value for hal_InvertAlphaOnConv_6D26FC.
 * @details Under the Glide renderer the flag stays 0.
 */
void __fastcall hal_SetInvertAlphaOnConv_57C8D0(char invertAlpha);

/**
 * @brief Expands a low-resolution alpha plane into a freshly allocated 8-bit plane.
 * @param srcPlane Source plane.
 * @param dstWidth Output width in bytes (the converter's srcWidth).
 * @param dstHeight Output height in rows (the converter's srcHeight).
 * @param scaleExponent log2 of the expansion factor.
 * @param planeFormat Bit 0: 1 = nibble-packed, 0 = 8-bit (callers pass 1 for format flag 0x800, 2 for
 *       0x400).
 * @return The allocated output plane; it is also returned with nothing written when dstHeight is 0.
 */
uint8_t *__fastcall hal_UpscaleTexture_57C8E0(char *srcPlane,
                                              uint16_t dstWidth,
                                              uint16_t dstHeight,
                                              char scaleExponent,
                                              char planeFormat);

/**
 * @brief Converts an I4 texture to 8-bit-luminance texels (L8, A8L8 or one-byte key/alpha forms).
 * @param dst Destination memory.
 * @param dstStride Destination row length in texels.
 * @param dstHeight Destination height; not read.
 * @param src I4 source.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param colorKey Colour key (high nibble of byte 0 is compared) or NULL.
 * @param flags Bit 3: A8L8 paths; bit 2: alpha = intensity.
 * @return Destination cursor after the last row.
 */
char *__fastcall hal_ConvI4_Lum8_57CAE0(char *dst,
                                        uint16_t dstStride,
                                        uint16_t dstHeight,
                                        char *src,
                                        uint16_t srcWidth,
                                        uint16_t srcHeight,
                                        char *colorKey,
                                        char flags);

/**
 * @brief Converts an I4 texture plus a blend alpha plane to two-byte A8L8 texels.
 * @param dst Destination memory.
 * @param dstStride Destination row length in texels.
 * @param dstHeight Destination height; not read.
 * @param src I4 source.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param alphaPlaneFormat hal_UpscaleTexture_57C8E0 planeFormat (1 = flag 0x800, 2 = flag 0x400).
 * @param blendSource Alpha plane pointer and scale exponent.
 * @return Destination cursor after the last row.
 * @details The plane is expanded with hal_UpscaleTexture_57C8E0 to srcWidth x srcHeight bytes and freed
 *          on return. Two texels per source byte, high nibble first: n | n << 4, then the next plane
 *          byte. Rows are srcWidth rounded up to even; advance 2 * (dstStride - evenWidth) bytes. Alpha
 *          is never inverted. No edge fill, no row replication.
 */
uint8_t *__fastcall hal_ConvI4Blend_Lum8_57CE90(uint8_t *dst,
                                                uint16_t dstStride,
                                                uint16_t dstHeight,
                                                uint8_t *src,
                                                uint16_t srcWidth,
                                                uint16_t srcHeight,
                                                int alphaPlaneFormat,
                                                struct hal_blend_source *blendSource);

/**
 * @brief Unpacks a CI4 texture to 8-bit palette indices, with a colour-key alpha byte when keyed.
 * @param dst Destination memory.
 * @param dstStride Destination row length in texels.
 * @param dstHeight Destination height; not read.
 * @param src CI4 source.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param palette RGB24 palette, 3 bytes per entry (read only with a key).
 * @param colorKey RGB colour key or NULL.
 * @return Destination cursor after the last row.
 * @details Two texels per source byte, high nibble first; rows are srcWidth rounded up to even. -
 *          colorKey: two bytes per texel, index then alpha = 0 when palette[index] (3 bytes) equals
 *          colorKey[0..2], else 0xFF; advance 2 * (dstStride - evenWidth). Glide only; the D3D
 *          dispatcher passes NULL. - otherwise: one byte per texel; advance dstStride - evenWidth. No
 *          edge fill, no row replication, alpha never inverted.
 */
uint8_t *__fastcall hal_ConvPal4bppToIdxCkey_57D780(uint8_t *dst,
                                                    uint16_t dstStride,
                                                    uint16_t dstHeight,
                                                    uint8_t *src,
                                                    uint16_t srcWidth,
                                                    uint16_t srcHeight,
                                                    uint8_t *palette,
                                                    uint8_t *colorKey);

/**
 * @brief Copies a CI8 texture as palette indices, with a colour-key alpha byte when keyed.
 * @param dst Destination memory.
 * @param dstWidth Destination row length in texels.
 * @param dstHeight Destination height in rows.
 * @param src CI8 source.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param palette RGB24 palette, 3 bytes per entry (read only with a key).
 * @param colorKey RGB colour key or NULL.
 * @return Destination cursor after the last row.
 * @details - colorKey: two bytes per texel, index then alpha = 0 when palette[index] (3 bytes) equals
 *          colorKey[0..2], else 0xFF. Glide only; the D3D dispatcher passes NULL. - otherwise: one byte
 *          per texel. Edge clamp on both paths: each row is filled to dstWidth with the last texel
 *          (unkeyed: src[-1]; keyed: the last index in CL and dst[-1]; CL holds the low byte of the src
 *          pointer until a texel was read, so an empty keyed row fills with that byte); rows
 *          srcHeight..dstHeight-1 are copies of the last row. Alpha is never inverted.
 */
char *__fastcall hal_ConvPal8bppToIdxCkey_57DC70(char *dst,
                                                 uint16_t dstWidth,
                                                 uint16_t dstHeight,
                                                 char *src,
                                                 uint16_t srcWidth,
                                                 uint16_t srcHeight,
                                                 uint8_t *palette,
                                                 uint8_t *colorKey);

/**
 * @brief Converts an IA44 texture to one-byte A4L4 texels (the two nibbles swapped).
 * @param dst Destination memory (1 byte per texel).
 * @param dstWidth Destination row length in texels.
 * @param dstHeight Destination height in rows.
 * @param src IA44 source.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param unusedColorKey Not read (callers pass 0).
 * @return Destination cursor after the last row.
 * @details Reached with a DDPF_LUMINANCE destination with gBits == 4 (format slot 193), and from
 *          glide_ConvertPixels_570210 (AI_44 target). Source byte: intensity high nibble, alpha low
 *          nibble. Output: (b << 4) | (b >> 4); when hal_InvertAlphaOnConv_6D26FC is set the alpha
 *          nibble is inverted first (b ^ 0xF). Edge clamp: each row is filled to dstWidth with the last
 *          byte (dst[-1], read even for an empty row); rows srcHeight..dstHeight-1 are copies of the
 *          last row.
 */
uint8_t *__fastcall hal_ConvIA44_LumAlpha4_57DEA0(uint8_t *dst,
                                                  uint16_t dstWidth,
                                                  uint16_t dstHeight,
                                                  uint8_t *src,
                                                  uint16_t srcWidth,
                                                  uint16_t srcHeight,
                                                  uint8_t *unusedColorKey);

/**
 * @brief Converts an I8 texture to 8-bit-luminance texels (L8 or A8L8).
 * @param dst Destination memory.
 * @param dstWidth Destination row length in texels.
 * @param dstHeight Destination height in rows (read by the flags bit 2 path only).
 * @param src I8 source.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param colorKey Colour key (byte 0 is compared) or NULL.
 * @param flags Bit 2: alpha = intensity.
 * @return Destination cursor after the last row.
 */
uint8_t *__fastcall hal_ConvI8_Lum8_57E200(uint8_t *dst,
                                           uint16_t dstWidth,
                                           uint16_t dstHeight,
                                           uint8_t *src,
                                           uint16_t srcWidth,
                                           uint16_t srcHeight,
                                           uint8_t *colorKey,
                                           char flags);

/**
 * @brief Converts an I8 texture plus a blend alpha plane to two-byte A8L8
 *        texels.
 *
 * The plane is expanded with hal_UpscaleTexture_57C8E0 to
 * srcWidth x srcHeight bytes and freed on return. Output per texel: i, plane
 * byte; advance 2 * (dstStride - srcWidth) bytes. Alpha is never inverted.
 * No edge fill, no row replication.
 *
 * @param dst               Destination memory.
 * @param dstStride         Destination row length in texels.
 * @param dstHeight         Destination height; not read.
 * @param src               I8 source.
 * @param srcWidth          Source width in texels.
 * @param srcHeight         Source height in rows.
 * @param alphaPlaneFormat  hal_UpscaleTexture_57C8E0 planeFormat (1 = flag
 *                          0x800, 2 = flag 0x400).
 * @param blendSource       Alpha plane pointer and scale exponent.
 * @return Destination cursor after the last row.
 */
uint8_t *__fastcall hal_ConvI8Blend_Lum8_57E3A0(uint8_t *dst,
                                                uint16_t dstStride,
                                                uint16_t dstHeight,
                                                uint8_t *src,
                                                uint16_t srcWidth,
                                                uint16_t srcHeight,
                                                int alphaPlaneFormat,
                                                struct hal_blend_source *blendSource);

/**
 * @brief Copies an IA88 texture to two-byte A8L8 texels.
 *
 * Words are copied unchanged; when hal_InvertAlphaOnConv_6D26FC is set each
 * word is XORed with 0xFF, which flips the low byte: the first source byte
 * (intensity), not the alpha byte. Advance dstStride - srcWidth words. No
 * edge fill, no row replication.
 *
 * @param dst             Destination memory (16-bit texels).
 * @param dstStride       Destination row length in texels.
 * @param dstHeight       Destination height; not read.
 * @param src             IA88 source: intensity byte, then alpha byte.
 * @param srcWidth        Source width in texels.
 * @param srcHeight       Source height in rows.
 * @param unusedColorKey  Not read (callers pass 0).
 * @return Destination cursor after the last row.
 */
uint16_t *__fastcall hal_ConvIA88_Lum8_57E920(uint16_t *dst,
                                              uint16_t dstStride,
                                              uint16_t dstHeight,
                                              int16_t *src,
                                              uint16_t srcWidth,
                                              uint16_t srcHeight,
                                              uint8_t *unusedColorKey);

/**
 * @brief Converts an ARGB1555 texture to a 16-bit RGB(A) texture.
 * @param dst Destination memory (16-bit texels).
 * @param dstWidth Destination row length in texels.
 * @param dstHeight Destination height in rows.
 * @param src ARGB1555 source words (bit 15 = alpha).
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position.
 * @param rBits Red bit count.
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param colorKey RGB colour key or NULL.
 * @param alphaPlaneFormat 0 = no alpha plane; 1/2 = hal_UpscaleTexture_57C8E0 planeFormat.
 * @param blendSource Alpha plane pointer and scale exponent; read only when alphaPlaneFormat & 3. The
 *       expanded plane is freed on return.
 * @return Destination cursor after the last row.
 */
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
                                               struct hal_blend_source *blendSource);

/**
 * @brief Converts an RGB24 texture (bytes R, G, B per texel) to a 16-bit RGB(A) texture.
 * @param dst Destination memory (16-bit texels).
 * @param dstWidth Destination row length in texels.
 * @param dstHeight Destination height in rows.
 * @param src RGB24 source.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position.
 * @param rBits Red bit count.
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param colorKey RGB colour key or NULL.
 * @return Destination cursor after the last row.
 * @details Alpha: with colorKey, 0 when the three bytes equal colorKey[0..2] else 0xFF; without a key
 *          0xFF, or 0 when hal_InvertAlphaOnConv_6D26FC is set. Each 8-bit channel value c8 is stored
 *          as (c8 >> (8 - xBits)) << xShift. Edge clamp: each row is filled to dstWidth with the last
 *          written texel (dst[-1], read even for an empty row); rows srcHeight..dstHeight-1 are copies
 *          of the last row. hal_ConvRGB24_32bpp_57F260 has the same texel logic.
 */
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
                                            uint8_t *colorKey);

/**
 * @brief Converts an RGBA32 texture (bytes R, G, B, A per texel) to a 16-bit RGB(A) texture.
 * @param dstStride Destination row length in texels (low 16 bits used).
 * @param dst Destination memory, 16-bit texels.
 * @param unusedEbx Not an input: EBX is saved at 0x57F44F and used as scratch.
 * @param dstHeight Destination height (low 16 bits used).
 * @param src RGBA32 source.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position.
 * @param rBits Red bit count.
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param unusedColorKey Not read (callers pass 0).
 * @return Destination cursor after the last row.
 * @details Alpha is the fourth byte, replaced by 0xFF - A when hal_InvertAlphaOnConv_6D26FC is set.
 *          Each 8-bit channel value c8 is stored as (c8 >> (8 - xBits)) << xShift. Edge clamp: each
 *          row is filled to dstStride with its last texel, and rows srcHeight..dstHeight-1 are copies of the last row.
 *          hal_ConvRGBA32_32bpp_57F5A0 has the same texel logic.
 */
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
                                             uint8_t *unusedColorKey);

/**
 * @brief Unpacks a CI4 texture with a 4-byte palette to (index, palette alpha) pairs.
 * @param dst Destination memory (2 bytes per texel).
 * @param dstWidth Destination row length in texels.
 * @param dstHeight Destination height in rows.
 * @param src CI4 source.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param palette Palette, 4 bytes per entry.
 * @param unusedColorKey Not read (the caller passes 0).
 * @return Destination cursor after the last row.
 * @details Used by the Glide path only. Rows are srcWidth rounded up to even, high nibble first; alpha
 *          = palette[index * 4 + 3], replaced by 0xFF - alpha when hal_InvertAlphaOnConv_6D26FC is
 *          set. Edge clamp: each row is filled to dstWidth with the last pair (read from dst - 2 even
 *          for an empty row); rows srcHeight..dstHeight-1 are copies of the last row (read from dst -
 *          rowBytes even when srcHeight is 0).
 */
uint8_t *__fastcall hal_ConvPal4bppToIdxAlpha_57D9C0(uint8_t *dst, uint16_t dstWidth, uint16_t dstHeight, uint8_t *src,
                                                     uint16_t srcWidth, uint16_t srcHeight, uint8_t *palette,
                                                     uint8_t *unusedColorKey);

/**
 * @brief Converts a CI8 texture with a 4-byte palette to (index, palette alpha) pairs.
 * @param dst Destination memory (2 bytes per texel).
 * @param dstWidth Destination row length in texels.
 * @param dstHeight Destination height in rows.
 * @param src CI8 source.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param palette Palette, 4 bytes per entry.
 * @param unusedColorKey Not read (the caller passes 0).
 * @return Destination cursor after the last row.
 * @details Used by the Glide path only. Alpha = palette[index * 4 + 3], replaced by 0xFF - alpha when
 *          hal_InvertAlphaOnConv_6D26FC is set. Edge clamp: each row is filled to dstWidth with
 *          src[-1] and dst[-1] (read even for an empty row); rows srcHeight..dstHeight-1 are copies
 *          of the last row.
 */
uint8_t *__fastcall hal_ConvPal8bppToIdxAlpha_57DB50(uint8_t *dst, uint16_t dstWidth, uint16_t dstHeight, uint8_t *src,
                                                     uint16_t srcWidth, uint16_t srcHeight, uint8_t *palette,
                                                     uint8_t *unusedColorKey);

/**
 * @brief Writes the RGB565 rounding residual of an RGB24 texture as 16-bit texels.
 * @param dst Destination memory (2 bytes per texel).
 * @param dstStride Destination row length in texels.
 * @param dstHeight Destination height; not read.
 * @param src RGB24 source.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @return Destination cursor after the last row.
 * @details Used by the Glide path only. Output per texel: low byte ((R >> 5) - R) & 7 in bits 7..5,
 *          ((G >> 6) - G) & 3 in bits 4..3, ((B >> 5) - B) & 7 in bits 2..0 (expanded low bits of the
 *          5:6:5 value minus the real low bits), high byte 0x80. The word is not ARGB1555. Advance
 *          dstStride - srcWidth texels; no row replication.
 */
uint8_t *__fastcall hal_ConvRGB24toARGB1555_57F1B0(uint8_t *dst, uint16_t dstStride, uint16_t dstHeight, char *src,
                                                   uint16_t srcWidth, uint16_t srcHeight);

/**
 * @brief Converts an I4 texture plus a separate blend alpha plane to a 16-bit RGB(A) texture.
 * @param dst Destination surface memory (16-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height (texHeight >> mip); not read.
 * @param src I4 source: two 4-bit intensities per byte, high nibble first.
 * @param srcWidth Source width in texels (rounded up to even: two texels per source byte).
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param alphaPlaneFormat hal_UpscaleTexture_57C8E0 mode: 1 = alpha plane packed 4-bit (format flag 0x800), 2 =
 *        8-bit plane (format flag 0x400).
 * @param blendSource Two dwords: [0] = low-resolution alpha plane (srcData[mip + 1]), [1] = scale exponent (the
 *        dispatcher's flags byte); expanded to srcWidth x srcHeight bytes, freed with gsys_free_584960 on return.
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * The low-resolution alpha plane is first expanded with hal_UpscaleTexture_57C8E0 to one byte per source texel.
 * Every source byte yields two texels: the nibble i (high first) is widened to i8 = i | i << 4 and used for R, G
 * and B; alpha is the next plane byte. Each 8-bit channel value c8 is stored as (c8 >> (8 - xBits)) << xShift.
 * Rows are srcWidth rounded up to even; after a row the cursor advances by dstStride - evenWidth texels (no edge
 * fill, no row replication). Alpha is never inverted.
 */
uint16_t *__fastcall hal_ConvI4Blend_16bpp_57CF50(uint16_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                                  uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                                  uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                                  uint8_t aShift, uint8_t aBits, int alphaPlaneFormat,
                                                  struct hal_blend_source *blendSource);

/**
 * @brief Converts an I4 texture plus a separate blend alpha plane to a 32-bit RGB(A) texture.
 * @param dst Destination surface memory (32-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height (texHeight >> mip); not read.
 * @param src I4 source: two 4-bit intensities per byte, high nibble first.
 * @param srcWidth Source width in texels (rounded up to even: two texels per source byte).
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param alphaPlaneFormat hal_UpscaleTexture_57C8E0 mode: 1 = alpha plane packed 4-bit (format flag 0x800), 2 =
 *        8-bit plane (format flag 0x400).
 * @param blendSource Two dwords: [0] = low-resolution alpha plane (srcData[mip + 1]), [1] = scale exponent (the
 *        dispatcher's flags byte); expanded to srcWidth x srcHeight bytes, freed with gsys_free_584960 on return.
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * The low-resolution alpha plane is first expanded with hal_UpscaleTexture_57C8E0 to one byte per source texel.
 * Every source byte yields two texels: the nibble i (high first) is widened to i8 = i | i << 4 and used for R, G
 * and B; alpha is the next plane byte. Each 8-bit channel value c8 is stored as (c8 >> (8 - xBits)) << xShift.
 * Rows are srcWidth rounded up to even; after a row the cursor advances by dstStride - evenWidth texels (no edge
 * fill, no row replication). Alpha is never inverted.
 */
uint32_t *__fastcall hal_ConvI4Blend_32bpp_57D150(uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                                  uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                                  uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                                  uint8_t aShift, uint8_t aBits, int alphaPlaneFormat,
                                                  struct hal_blend_source *blendSource);

/**
 * @brief Converts an I4 texture to a 4-bit-luminance destination (A4L4 8-bit or L4 4-bit texels).
 * @param dst Destination surface memory (8-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows; only the alphaFlags & 4 path replicates the last row up to it.
 * @param src I4 source: two 4-bit intensities per byte, high nibble first.
 * @param srcWidth Source width in texels (rounded up to even: two texels per source byte).
 * @param srcHeight Source height in rows.
 * @param colorKey Colour key (only the high nibble of byte 0 is used) or NULL.
 * @param alphaFlags Bit 2 (0x04): alpha = intensity, with edge clamp. Other bits ignored.
 * @return Destination cursor after the last written byte.
 * @details Used by the Direct3D path only.
 *
 * Selected by the dispatcher for DDPF_LUMINANCE targets with gBits == 4. Three paths:
 * - colorKey != NULL: one A4L4 byte per texel, luminance = nibble, alpha nibble = 0xF unless the nibble equals
 *   colorKey[0] >> 4 (then 0); row advance dstStride - evenWidth.
 * - alphaFlags & 4 (format 0x2000, or a luminance format with alpha): one byte per texel, value = n | n << 4
 *   (alpha = luminance); only the second texel of each pair is inverted (0xFF - value) when
 *   hal_InvertAlphaOnConv_6D26FC is set. The row is padded to dstStride with the last byte and rows up to
 *   dstHeight replicate the last row.
 * - otherwise (L4 destination): the packed source bytes are copied unchanged, (evenWidth + 1) >> 1 bytes per row,
 *   with no row padding.
 */
uint8_t *__fastcall hal_ConvI4_Lum4_57D390(uint8_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                           uint16_t srcWidth, uint16_t srcHeight, uint8_t *colorKey,
                                           uint8_t alphaFlags);

/**
 * @brief Converts an I8 texture to a 4-bit-luminance destination (A4L4 8-bit or L4 4-bit texels).
 * @param dst Destination surface memory (8-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height (texHeight >> mip); not read.
 * @param src I8 source: one 8-bit intensity per byte.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param colorKey Colour key (high nibble of byte 0 is compared) or NULL.
 * @param alphaFlags Bit 2 (0x04): alpha = intensity. Other bits ignored.
 * @return Destination cursor after the last written byte.
 * @details Used by the Direct3D path only.
 *
 * Pairs of source texels are processed per iteration ((srcWidth + 1) >> 1 pairs, so an odd width reads and writes
 * one texel past the row). Luminance is the high nibble of each byte.
 * - colorKey != NULL: byte = l | (l != colorKey[0] >> 4 ? 0xF0 : 0); row advance dstStride - srcWidth.
 * - alphaFlags & 4: first texel l | l << 4, second texel l | l << 4, or l | (0xFF - (l << 4)) when
 *   hal_InvertAlphaOnConv_6D26FC is set (second texel only); row advance dstStride - srcWidth.
 * - otherwise (L4): one byte per pair, (src[0] >> 4) | (src[1] & 0xF0); row advance (dstStride - srcWidth) >> 1
 *   (signed shift).
 */
uint8_t *__fastcall hal_ConvI8_Lum4_57D5C0(uint8_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                           uint16_t srcWidth, uint16_t srcHeight, uint8_t *colorKey,
                                           uint8_t alphaFlags);

/**
 * @brief Copies a CI4 texture into a DDPF_PALETTEINDEXED4 surface, optionally swapping nibbles.
 * @param dst Destination surface memory (4-bit texels, two per byte).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height (texHeight >> mip); not read.
 * @param src CI4 source: two 4-bit palette indices per byte, high nibble first.
 * @param srcWidth Source width in texels (rounded up to even: two texels per source byte).
 * @param srcHeight Source height in rows.
 * @param unusedPalette Palette pointer; not read.
 * @param swapNibbles Non-zero: swap the two nibbles of every byte.
 * @return Destination cursor after the last written byte.
 * @details Used by the Direct3D path only.
 *
 * Copies (evenWidth + 1) >> 1 bytes per row; with swapNibbles each byte b is stored as (b << 4) | (b >> 4)
 * (DirectDraw keeps the first texel in the low nibble). The row cursor advances by (dstStride - evenWidth) >> 1
 * bytes (signed shift). The dispatcher always passes swapNibbles = 1.
 */
uint8_t *__fastcall hal_ConvCI4_CI4_57D8F0(uint8_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                           uint16_t srcWidth, uint16_t srcHeight, uint8_t *unusedPalette,
                                           uint8_t swapNibbles);

/**
 * @brief Converts an IA88 texture to A4L4 luminance texels.
 * @param dst Destination surface memory (8-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height (texHeight >> mip); not read.
 * @param src IA88 source: two bytes per texel, intensity then alpha.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param unusedColorKey Not read (the dispatcher passes NULL).
 * @return Destination cursor after the last written byte.
 * @details Used by the Direct3D path only.
 *
 * One output byte per texel: (I >> 4) | (A & 0xF0), where A is replaced by 0xFF - A when
 * hal_InvertAlphaOnConv_6D26FC is set. Row advance dstStride - srcWidth bytes.
 */
uint8_t *__fastcall hal_ConvIA88_Lum4_57E0B0(uint8_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                             uint16_t srcWidth, uint16_t srcHeight, uint8_t *unusedColorKey);

/**
 * @brief Converts an IA44 texture to 8-bit-luminance A8L8 texels.
 * @param dst Destination surface memory (16-bit A8L8 texels, byte addressed).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height (texHeight >> mip); not read.
 * @param src IA44 source: one byte per texel, intensity in the high nibble, alpha in the low nibble.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param unusedColorKey Not read (the dispatcher passes NULL).
 * @return Destination cursor after the last written byte.
 * @details Used by the Direct3D path only.
 *
 * Two output bytes per texel: luminance i | i << 4 (high nibble) then alpha a | a << 4 (low nibble), the alpha
 * byte inverted (0xFF - value) when hal_InvertAlphaOnConv_6D26FC is set. Selected for DDPF_LUMINANCE targets with
 * gBits != 4. Row advance 2 * (dstStride - srcWidth) bytes.
 */
uint8_t *__fastcall hal_ConvIA44_Lum8_57E140(uint8_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                             uint16_t srcWidth, uint16_t srcHeight, uint8_t *unusedColorKey);

/**
 * @brief Converts an I8 texture plus a blend alpha plane to A4L4 luminance texels.
 * @param dst Destination surface memory (8-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height (texHeight >> mip); not read.
 * @param src I8 source: one 8-bit intensity per byte.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param alphaPlaneFormat hal_UpscaleTexture_57C8E0 mode: 1 = alpha plane packed 4-bit (format flag 0x800), 2 =
 *        8-bit plane (format flag 0x400).
 * @param blendSource Two dwords: [0] = low-resolution alpha plane (srcData[mip + 1]), [1] = scale exponent (the
 *        dispatcher's flags byte); expanded to srcWidth x srcHeight bytes, freed with gsys_free_584960 on return.
 * @return Destination cursor after the last written byte.
 * @details Used by the Direct3D path only.
 *
 * The alpha plane is expanded with hal_UpscaleTexture_57C8E0; each output byte is (I >> 4) | (alphaPlaneByte &
 * 0xF0). Row advance dstStride - srcWidth. Alpha is never inverted.
 */
uint8_t *__fastcall hal_ConvI8Blend_Lum4_57E430(uint8_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                                uint16_t srcWidth, uint16_t srcHeight, int alphaPlaneFormat,
                                                struct hal_blend_source *blendSource);

/**
 * @brief Converts an I8 texture plus a blend alpha plane to a 16-bit RGB(A) texture.
 * @param dst Destination surface memory (16-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src I8 source: one 8-bit intensity per byte.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param alphaPlaneFormat hal_UpscaleTexture_57C8E0 mode: 1 = alpha plane packed 4-bit (format flag 0x800), 2 =
 *        8-bit plane (format flag 0x400).
 * @param blendSource Two dwords: [0] = low-resolution alpha plane (srcData[mip + 1]), [1] = scale exponent (the
 *        dispatcher's flags byte); expanded to srcWidth x srcHeight bytes, freed with gsys_free_584960 on return.
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * The alpha plane is expanded with hal_UpscaleTexture_57C8E0; R = G = B = I, alpha = plane byte (never inverted).
 * Each 8-bit channel value c8 is stored as (c8 >> (8 - xBits)) << xShift. Edge clamp: after each row the remaining
 * dstStride - written texels are filled with the last written texel (the texel before the row start when the row
 * is empty); after the last row, rows up to dstHeight are copies of the last row (read from dst - dstStride even
 * when srcHeight is 0).
 */
uint16_t *__fastcall hal_ConvI8Blend_16bpp_57E4D0(uint16_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                                  uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                                  uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                                  uint8_t aShift, uint8_t aBits, int alphaPlaneFormat,
                                                  struct hal_blend_source *blendSource);

/**
 * @brief Converts an I8 texture plus a blend alpha plane to a 32-bit RGB(A) texture.
 * @param dst Destination surface memory (32-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src I8 source: one 8-bit intensity per byte.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param alphaPlaneFormat hal_UpscaleTexture_57C8E0 mode: 1 = alpha plane packed 4-bit (format flag 0x800), 2 =
 *        8-bit plane (format flag 0x400).
 * @param blendSource Two dwords: [0] = low-resolution alpha plane (srcData[mip + 1]), [1] = scale exponent (the
 *        dispatcher's flags byte); expanded to srcWidth x srcHeight bytes, freed with gsys_free_584960 on return.
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * The alpha plane is expanded with hal_UpscaleTexture_57C8E0; R = G = B = I, alpha = plane byte (never inverted).
 * Each 8-bit channel value c8 is stored as (c8 >> (8 - xBits)) << xShift. Edge clamp: after each row the remaining
 * dstStride - written texels are filled with the last written texel (the texel before the row start when the row
 * is empty); after the last row, rows up to dstHeight are copies of the last row (read from dst - dstStride even
 * when srcHeight is 0).
 */
uint32_t *__fastcall hal_ConvI8Blend_32bpp_57E6F0(uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                                  uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                                  uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                                  uint8_t aShift, uint8_t aBits, int alphaPlaneFormat,
                                                  struct hal_blend_source *blendSource);

/**
 * @brief Converts an ARGB1555 texture to a 32-bit RGB(A) texture.
 * @param dst Destination surface memory (32-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src ARGB1555 source words (bit 15 = alpha).
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param colorKey RGB colour key (3 bytes) or NULL.
 * @param alphaPlaneFormat 0 = no alpha plane; 1/2 = hal_UpscaleTexture_57C8E0 mode of the blend alpha plane
 *        (format flags 0x800/0x400).
 * @param blendSource Two dwords (alpha plane pointer, scale exponent); read only when alphaPlaneFormat & 3. The
 *        expanded plane is freed on return.
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * Source word w: R5 = (w >> 10) & 31, G5 = (w >> 5) & 31, B5 = w & 31, widened as (c << 3) | (c >> 2). Alpha: with
 * colorKey, 0 when (R8, G8, B8) equals colorKey[0..2] else 0xFF (not inverted); otherwise the expanded alpha-plane
 * byte when alphaPlaneFormat & 3, else 0xFF/0 from bit 15; these two are replaced by 0xFF - alpha when
 * hal_InvertAlphaOnConv_6D26FC is set. Each 8-bit channel value c8 is stored as (c8 >> (8 - xBits)) << xShift.
 * Edge clamp: after each row the remaining dstStride - written texels are filled with the last written texel (the
 * texel before the row start when the row is empty); after the last row, rows up to dstHeight are copies of the
 * last row (read from dst - dstStride even when srcHeight is 0).
 */
uint32_t *__fastcall hal_ConvARGB1555_32bpp_57ECA0(uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint16_t *src,
                                                   uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                                   uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                                   uint8_t aShift, uint8_t aBits, uint8_t *colorKey,
                                                   int alphaPlaneFormat, struct hal_blend_source *blendSource);

/**
 * @brief Converts an RGB24 texture (3 bytes R, G, B per texel) to a 32-bit RGB(A) texture.
 * @param dst Destination surface memory (32-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src RGB24 source, bytes R, G, B per texel.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param colorKey RGB colour key (3 bytes) or NULL.
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * Alpha: with colorKey, 0 when the three bytes equal colorKey[0..2] else 0xFF; without a key 0xFF, or 0 when
 * hal_InvertAlphaOnConv_6D26FC is set. Each 8-bit channel value c8 is stored as (c8 >> (8 - xBits)) << xShift.
 * Edge clamp: each row is filled to dstStride with its last texel, and rows srcHeight..dstHeight-1 are copies of
 * the last row. An empty picture writes nothing.
 */
uint32_t *__fastcall hal_ConvRGB24_32bpp_57F260(uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                                uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                                uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                                uint8_t aShift, uint8_t aBits, uint8_t *colorKey);

/**
 * @brief Converts an RGBA32 texture (4 bytes R, G, B, A per texel) to a 32-bit RGB(A) texture.
 * @param dst Destination surface memory (32-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src RGBA32 source, bytes R, G, B, A per texel.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param unusedColorKey Not read (the dispatcher passes NULL).
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * Alpha is the fourth byte, replaced by 0xFF - A when hal_InvertAlphaOnConv_6D26FC is set. Each 8-bit channel
 * value c8 is stored as (c8 >> (8 - xBits)) << xShift.
 * Edge clamp: each row is filled to dstStride with its last texel, and rows srcHeight..dstHeight-1 are copies of
 * the last row. An empty picture writes nothing.
 */
uint32_t *__fastcall hal_ConvRGBA32_32bpp_57F5A0(uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                                 uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                                 uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                                 uint8_t aShift, uint8_t aBits, uint8_t *unusedColorKey);

/**
 * @brief Converts an I4 texture to a 16-bit RGB(A) texture (alpha from intensity or colour key).
 * @param dst Destination surface memory (16-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src I4 source: two 4-bit intensities per byte, high nibble first.
 * @param srcWidth Source width in texels (rounded up to even: two texels per source byte).
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param colorKey Colour key (3 bytes, compared with the widened intensity) or NULL.
 * @param unusedAlphaFlags The dispatcher's 0/4 alpha mode; not read (alpha always follows the intensity when no
 *        key is given).
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * Texel x takes the high nibble when x is even and the low nibble (then advances src) when x is odd; the nibble n
 * is widened to i8 = n | n << 4. R = G = B = i8. Alpha: with colorKey, 0 when i8 equals all of colorKey[0], [1],
 * [2] else 0xFF; without a key alpha = i8, or 0xFF - i8 when hal_InvertAlphaOnConv_6D26FC is set. Each 8-bit
 * channel value c8 is stored as (c8 >> (8 - xBits)) << xShift. Edge clamp: after each row the remaining dstStride
 * - written texels are filled with the last written texel (the texel before the row start when the row is empty);
 * after the last row, rows up to dstHeight are copies of the last row (read from dst - dstStride even when
 * srcHeight is 0).
 */
uint16_t *__fastcall hal_ConvI4_16bpp_57F740(uint16_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                             uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                             uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                             uint8_t aShift, uint8_t aBits, uint8_t *colorKey, int unusedAlphaFlags);

/**
 * @brief Converts an I8 texture to a 16-bit RGB(A) texture (alpha from intensity or colour key).
 * @param dst Destination surface memory (16-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src I8 source: one 8-bit intensity per byte.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param colorKey Colour key (3 bytes, compared with the intensity) or NULL.
 * @param unusedAlphaFlags The dispatcher's 0/4 alpha mode; not read (alpha always follows the intensity when no
 *        key is given).
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * i8 is the source byte. R = G = B = i8. Alpha: with colorKey, 0 when i8 equals all of colorKey[0], [1], [2] else
 * 0xFF; without a key alpha = i8, or 0xFF - i8 when hal_InvertAlphaOnConv_6D26FC is set. Each 8-bit channel value
 * c8 is stored as (c8 >> (8 - xBits)) << xShift. Edge clamp: after each row the remaining dstStride - written
 * texels are filled with the last written texel (the texel before the row start when the row is empty); after the
 * last row, rows up to dstHeight are copies of the last row (read from dst - dstStride even when srcHeight is 0).
 */
uint16_t *__fastcall hal_ConvI8_16bpp_57F960(uint16_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                             uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                             uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                             uint8_t aShift, uint8_t aBits, uint8_t *colorKey, int unusedAlphaFlags);

/**
 * @brief Converts an I4 texture to a 32-bit RGB(A) texture (alpha from intensity or colour key).
 * @param dst Destination surface memory (32-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src I4 source: two 4-bit intensities per byte, high nibble first.
 * @param srcWidth Source width in texels (rounded up to even: two texels per source byte).
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param colorKey Colour key (3 bytes, compared with the widened intensity) or NULL.
 * @param unusedAlphaFlags The dispatcher's 0/4 alpha mode; not read (alpha always follows the intensity when no
 *        key is given).
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * Texel x takes the high nibble when x is even and the low nibble (then advances src) when x is odd; the nibble n
 * is widened to i8 = n | n << 4. R = G = B = i8. Alpha: with colorKey, 0 when i8 equals all of colorKey[0], [1],
 * [2] else 0xFF; without a key alpha = i8, or 0xFF - i8 when hal_InvertAlphaOnConv_6D26FC is set. Each 8-bit
 * channel value c8 is stored as (c8 >> (8 - xBits)) << xShift. Edge clamp: after each row the remaining dstStride
 * - written texels are filled with the last written texel (the texel before the row start when the row is empty);
 * after the last row, rows up to dstHeight are copies of the last row (read from dst - dstStride even when
 * srcHeight is 0).
 */
uint32_t *__fastcall hal_ConvI4_32bpp_57FB70(uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                             uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                             uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                             uint8_t aShift, uint8_t aBits, uint8_t *colorKey, int unusedAlphaFlags);

/**
 * @brief Converts an I8 texture to a 32-bit RGB(A) texture (alpha from intensity or colour key).
 * @param dst Destination surface memory (32-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src I8 source: one 8-bit intensity per byte.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param colorKey Colour key (3 bytes, compared with the intensity) or NULL.
 * @param unusedAlphaFlags The dispatcher's 0/4 alpha mode; not read (alpha always follows the intensity when no
 *        key is given).
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * i8 is the source byte. R = G = B = i8. Alpha: with colorKey, 0 when i8 equals all of colorKey[0], [1], [2] else
 * 0xFF; without a key alpha = i8, or 0xFF - i8 when hal_InvertAlphaOnConv_6D26FC is set. Each 8-bit channel value
 * c8 is stored as (c8 >> (8 - xBits)) << xShift. Edge clamp: after each row the remaining dstStride - written
 * texels are filled with the last written texel (the texel before the row start when the row is empty); after the
 * last row, rows up to dstHeight are copies of the last row (read from dst - dstStride even when srcHeight is 0).
 */
uint32_t *__fastcall hal_ConvI8_32bpp_57FDB0(uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                             uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                             uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                             uint8_t aShift, uint8_t aBits, uint8_t *colorKey, int unusedAlphaFlags);

/**
 * @brief Converts an IA44 texture to a 16-bit RGB(A) texture.
 * @param dst Destination surface memory (16-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src IA44 source: one byte per texel, intensity in the high nibble, alpha in the low nibble.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param colorKey Colour key (3 bytes, compared with the intensity) or NULL (the dispatcher passes NULL).
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * i8 = I | I << 4 from the high nibble, a8 = A | A << 4 from the low nibble. Alpha: with colorKey, 0 when i8
 * equals colorKey[0], [1] and [2] else 0xFF; otherwise a8, or 0xFF - a8 when hal_InvertAlphaOnConv_6D26FC is set.
 * R = G = B = i8. Each 8-bit channel value c8 is stored as (c8 >> (8 - xBits)) << xShift. Edge clamp: after each
 * row the remaining dstStride - written texels are filled with the last written texel (the texel before the row
 * start when the row is empty); after the last row, rows up to dstHeight are copies of the last row (read from dst
 * - dstStride even when srcHeight is 0).
 */
uint16_t *__fastcall hal_ConvIA44_16bpp_57FFD0(uint16_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                               uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                               uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                               uint8_t aShift, uint8_t aBits, uint8_t *colorKey);

/**
 * @brief Converts an IA88 texture to a 16-bit RGB(A) texture.
 * @param dst Destination surface memory (16-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param ebxScratch Not read.
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src IA88 source: two bytes per texel, intensity then alpha.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param colorKey Colour key (3 bytes, compared with the intensity) or NULL (the dispatcher passes NULL).
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * i8 = first byte, alpha = second byte (0xFF - A when hal_InvertAlphaOnConv_6D26FC is set); with colorKey the
 * alpha is then overridden: 0 when i8 equals colorKey[0], [1] and [2], else 0xFF. R = G = B = i8. Each 8-bit
 * channel value c8 is stored as (c8 >> (8 - xBits)) << xShift. Edge clamp: after each row the remaining dstStride
 * - written texels are filled with the last written texel (the texel before the row start when the row is empty);
 * after the last row, rows up to dstHeight are copies of the last row (read from dst - dstStride even when
 * srcHeight is 0).
 */
uint16_t *__fastcall hal_ConvIA88_16bpp_580220(uint16_t *dst, int dstStride, uint32_t ebxScratch, uint16_t dstHeight,
                                               uint8_t *src, uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift,
                                               uint8_t rBits, uint8_t gShift, uint8_t gBits, uint8_t bShift,
                                               uint8_t bBits, uint8_t aShift, uint8_t aBits, uint8_t *colorKey);

/**
 * @brief Converts an IA44 texture to a 32-bit RGB(A) texture.
 * @param dst Destination surface memory (32-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src IA44 source: one byte per texel, intensity in the high nibble, alpha in the low nibble.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param colorKey Colour key (3 bytes, compared with the intensity) or NULL (the dispatcher passes NULL).
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * i8 = I | I << 4 from the high nibble, a8 = A | A << 4 from the low nibble. Alpha: with colorKey, 0 when i8
 * equals colorKey[0], [1] and [2] else 0xFF; otherwise a8, or 0xFF - a8 when hal_InvertAlphaOnConv_6D26FC is set.
 * R = G = B = i8. Each 8-bit channel value c8 is stored as (c8 >> (8 - xBits)) << xShift. Edge clamp: after each
 * row the remaining dstStride - written texels are filled with the last written texel (the texel before the row
 * start when the row is empty); after the last row, rows up to dstHeight are copies of the last row (read from dst
 * - dstStride even when srcHeight is 0).
 */
uint32_t *__fastcall hal_ConvIA44_32bpp_580430(uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                               uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                               uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                               uint8_t aShift, uint8_t aBits, uint8_t *colorKey);

/**
 * @brief Converts an IA88 texture to a 32-bit RGB(A) texture.
 * @param dst Destination surface memory (32-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src IA88 source: two bytes per texel, intensity then alpha.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param colorKey Colour key (3 bytes, compared with the intensity) or NULL (the dispatcher passes NULL).
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * i8 = first byte, alpha = second byte (0xFF - A when hal_InvertAlphaOnConv_6D26FC is set); with colorKey the
 * alpha is then overridden: 0 when i8 equals colorKey[0], [1] and [2], else 0xFF. R = G = B = i8. Each 8-bit
 * channel value c8 is stored as (c8 >> (8 - xBits)) << xShift. Edge clamp: after each row the remaining dstStride
 * - written texels are filled with the last written texel (the texel before the row start when the row is empty);
 * after the last row, rows up to dstHeight are copies of the last row (read from dst - dstStride even when
 * srcHeight is 0).
 */
uint32_t *__fastcall hal_ConvIA88_32bpp_580680(uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                               uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                               uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                               uint8_t aShift, uint8_t aBits, uint8_t *colorKey);

/**
 * @brief Converts a CI4 texture to a 16-bit RGB(A) texture through the palette.
 * @param dst Destination surface memory (16-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src CI4 source: two 4-bit palette indices per byte, high nibble first.
 * @param srcWidth Source width in texels (rounded up to even: two texels per source byte).
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param palette Palette entries (3 or 4 bytes each).
 * @param colorKey RGB colour key (3 bytes) or NULL.
 * @param paletteHasAlpha Non-zero: 4-byte RGBA entries (the dispatcher passes 1 for format bit 15, 0 otherwise).
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * Texel x takes the high nibble of the source byte when x is even and the low nibble (then advances src) when x is
 * odd; srcWidth is rounded up to even. paletteHasAlpha != 0: 4-byte entries R, G, B, A, alpha = A (0xFF - A when
 * hal_InvertAlphaOnConv_6D26FC is set); otherwise 3-byte entries R, G, B, alpha = 0xFF (0 when the flag is set).
 * With colorKey the alpha is then overridden: 0 when the entry's R, G, B equal colorKey[0..2], else 0xFF. Each
 * 8-bit channel value c8 is stored as (c8 >> (8 - xBits)) << xShift. Edge clamp: after each row the remaining
 * dstStride - written texels are filled with the last written texel (the texel before the row start when the row
 * is empty); after the last row, rows up to dstHeight are copies of the last row (read from dst - dstStride even
 * when srcHeight is 0).
 */
uint16_t *__fastcall hal_ConvCI4_16bpp_5808A0(uint16_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                              uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                              uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                              uint8_t aShift, uint8_t aBits, uint8_t *palette, uint8_t *colorKey,
                                              uint8_t paletteHasAlpha);

/**
 * @brief Converts a CI4 texture to a 32-bit RGB(A) texture through the palette.
 * @param dst Destination surface memory (32-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src CI4 source: two 4-bit palette indices per byte, high nibble first.
 * @param srcWidth Source width in texels (rounded up to even: two texels per source byte).
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param palette Palette entries (3 or 4 bytes each).
 * @param colorKey RGB colour key (3 bytes) or NULL.
 * @param paletteHasAlpha Non-zero: 4-byte RGBA entries (the dispatcher passes 1 for format bit 15, 0 otherwise).
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * Texel x takes the high nibble of the source byte when x is even and the low nibble (then advances src) when x is
 * odd; srcWidth is rounded up to even. paletteHasAlpha != 0: 4-byte entries R, G, B, A, alpha = A (0xFF - A when
 * hal_InvertAlphaOnConv_6D26FC is set); otherwise 3-byte entries R, G, B, alpha = 0xFF (0 when the flag is set).
 * With colorKey the alpha is then overridden: 0 when the entry's R, G, B equal colorKey[0..2], else 0xFF. Each
 * 8-bit channel value c8 is stored as (c8 >> (8 - xBits)) << xShift. Edge clamp: after each row the remaining
 * dstStride - written texels are filled with the last written texel (the texel before the row start when the row
 * is empty); after the last row, rows up to dstHeight are copies of the last row (read from dst - dstStride even
 * when srcHeight is 0).
 */
uint32_t *__fastcall hal_ConvCI4_32bpp_580B20(uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                              uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                              uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                              uint8_t aShift, uint8_t aBits, uint8_t *palette, uint8_t *colorKey,
                                              uint8_t paletteHasAlpha);

/**
 * @brief Converts a CI8 texture to a 16-bit RGB(A) texture through the palette.
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dst Destination surface memory (16-bit texels).
 * @param ebxScratch Not read.
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src CI8 source: one 8-bit palette index per byte.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param palette Palette entries (3 or 4 bytes each).
 * @param colorKey RGB colour key (3 bytes) or NULL.
 * @param paletteHasAlpha Non-zero: 4-byte RGBA entries (the dispatcher passes 1 for format bit 15, 0 otherwise).
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * One index byte per texel; the palette offset is computed in 16 bits (index * 4 or index * 3). paletteHasAlpha !=
 * 0: 4-byte entries R, G, B, A, alpha = A (0xFF - A when hal_InvertAlphaOnConv_6D26FC is set); otherwise 3-byte
 * entries R, G, B, alpha = 0xFF (0 when the flag is set). With colorKey the alpha is then overridden: 0 when the
 * entry's R, G, B equal colorKey[0..2], else 0xFF. Each 8-bit channel value c8 is stored as (c8 >> (8 - xBits)) <<
 * xShift. Edge clamp: after each row the remaining dstStride - written texels are filled with the last written
 * texel (the texel before the row start when the row is empty); after the last row, rows up to dstHeight are
 * copies of the last row (read from dst - dstStride even when srcHeight is 0).
 */
uint16_t *__fastcall hal_ConvCI8_16bpp_580DE0(uint16_t dstStride, uint16_t *dst, int ebxScratch, uint16_t dstHeight,
                                              uint8_t *src, uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift,
                                              uint8_t rBits, uint8_t gShift, uint8_t gBits, uint8_t bShift,
                                              uint8_t bBits, uint8_t aShift, uint8_t aBits, uint8_t *palette,
                                              uint8_t *colorKey, uint8_t paletteHasAlpha);

/**
 * @brief Converts a CI8 texture to a 32-bit RGB(A) texture through the palette.
 * @param dst Destination surface memory (32-bit texels).
 * @param dstStride Destination row length in texels (d3d_texture.texWidth >> mip).
 * @param dstHeight Destination height in rows (texHeight >> mip); rows srcHeight..dstHeight-1 are filled with
 *        copies of the last converted row.
 * @param src CI8 source: one 8-bit palette index per byte.
 * @param srcWidth Source width in texels.
 * @param srcHeight Source height in rows.
 * @param rShift Red bit position in the destination texel.
 * @param rBits Red bit count (channel value is c8 >> (8 - rBits)).
 * @param gShift Green bit position.
 * @param gBits Green bit count.
 * @param bShift Blue bit position.
 * @param bBits Blue bit count.
 * @param aShift Alpha bit position.
 * @param aBits Alpha bit count (0 drops the alpha term).
 * @param palette Palette entries (3 or 4 bytes each).
 * @param colorKey RGB colour key (3 bytes) or NULL.
 * @param paletteHasAlpha Non-zero: 4-byte RGBA entries (the dispatcher passes 1 for format bit 15, 0 otherwise).
 * @return Destination cursor after the last written texel.
 * @details Used by the Direct3D path only.
 *
 * One index byte per texel; the palette offset is computed in 16 bits (index * 4 or index * 3). paletteHasAlpha !=
 * 0: 4-byte entries R, G, B, A, alpha = A (0xFF - A when hal_InvertAlphaOnConv_6D26FC is set); otherwise 3-byte
 * entries R, G, B, alpha = 0xFF (0 when the flag is set). With colorKey the alpha is then overridden: 0 when the
 * entry's R, G, B equal colorKey[0..2], else 0xFF. Each 8-bit channel value c8 is stored as (c8 >> (8 - xBits)) <<
 * xShift. Edge clamp: after each row the remaining dstStride - written texels are filled with the last written
 * texel (the texel before the row start when the row is empty); after the last row, rows up to dstHeight are
 * copies of the last row (read from dst - dstStride even when srcHeight is 0).
 */
uint32_t *__fastcall hal_ConvCI8_32bpp_581030(uint32_t *dst, uint16_t dstStride, uint16_t dstHeight, uint8_t *src,
                                              uint16_t srcWidth, uint16_t srcHeight, uint8_t rShift, uint8_t rBits,
                                              uint8_t gShift, uint8_t gBits, uint8_t bShift, uint8_t bBits,
                                              uint8_t aShift, uint8_t aBits, uint8_t *palette, uint8_t *colorKey,
                                              uint8_t paletteHasAlpha);

#ifdef __cplusplus
}
#endif
