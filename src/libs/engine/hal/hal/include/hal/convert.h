#pragma once

/**
 * @file convert.h
 * @brief HAL pixel-format converters: texture and palette transcoders that
 *        write the layout a backend asked for.
 *
 * These converters do not dispatch through @c hal_backend_vtable. They are
 * pure pixel-data transforms called by both the D3D texture path
 * (@c d3d_ConvertPixels_571210) and the Glide texture path. The converters of
 * the same object file that only one backend calls are declared in
 * d3d_internal.h (d3d_Conv*) and glide/convert.h (glide_Conv*).
 *
 * Class names in the converter names follow the source texel layout: I4 and
 * I8 (intensity), IA44 and IA88 (intensity + alpha), Pal4bpp and Pal8bpp
 * (palette indices), ARGB1555, RGB24 and RGBA32 (direct colour). The
 * destination layout follows the underscore: Lum8 (8-bit luminance,
 * optionally with a second alpha byte), LumAlpha4, 16bpp (caller-described
 * bitfields) or palette indices with an alpha byte.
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
 *          of the last row. d3d_ConvRGB24_32bpp_57F260 has the same texel logic.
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
 *          d3d_ConvRGBA32_32bpp_57F5A0 has the same texel logic.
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

#ifdef __cplusplus
}
#endif
