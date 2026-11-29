#pragma once

/**
 * @file convert.h
 * @brief Glide-only pixel-format converters: the three transcoders of the
 *        converter object file that only the Glide texture path calls.
 *
 * They sit between the shared hal_Conv* converters (hal/convert.h) and the
 * D3D-only d3d_Conv* converters in the same object file. Like the others they
 * are pure pixel-data transforms; the two palette converters read
 * hal_InvertAlphaOnConv_6D26FC, which hal_SetInvertAlphaOnConv_57C8D0 sets
 * only from the D3D device state, so under the Glide renderer it stays 0.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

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
 * @details Rows are srcWidth rounded up to even, high nibble first; alpha = palette[index * 4 + 3],
 *          replaced by 0xFF - alpha when hal_InvertAlphaOnConv_6D26FC is set. Edge clamp: each row is
 *          filled to dstWidth with the last pair (read from dst - 2 even for an empty row); rows
 *          srcHeight..dstHeight-1 are copies of the last row (read from dst - rowBytes even when
 *          srcHeight is 0).
 */
uint8_t *__fastcall glide_ConvPal4bppToIdxAlpha_57D9C0(uint8_t *dst,
                                                       uint16_t dstWidth,
                                                       uint16_t dstHeight,
                                                       uint8_t *src,
                                                       uint16_t srcWidth,
                                                       uint16_t srcHeight,
                                                       uint8_t *palette,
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
 * @details Edge clamp: each row is filled to dstWidth with src[-1] and dst[-1] (read even for an empty
 *          row); rows srcHeight..dstHeight-1 are copies of the last row.
 */
uint8_t *__fastcall glide_ConvPal8bppToIdxAlpha_57DB50(uint8_t *dst,
                                                       uint16_t dstWidth,
                                                       uint16_t dstHeight,
                                                       uint8_t *src,
                                                       uint16_t srcWidth,
                                                       uint16_t srcHeight,
                                                       uint8_t *palette,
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
 * @details Output per texel: low byte ((R >> 5) - R) & 7 in bits 7..5, ((G >> 6) - G) & 3 in bits 4..3,
 *          ((B >> 5) - B) & 7 in bits 2..0 (expanded low bits of the 5:6:5 value minus the real low
 *          bits), high byte 0x80. The word is not ARGB1555. Advance dstStride - srcWidth texels; no row
 *          replication.
 */
uint8_t *__fastcall glide_ConvRGB24toARGB1555_57F1B0(uint8_t *dst,
                                                     uint16_t dstStride,
                                                     uint16_t dstHeight,
                                                     char *src,
                                                     uint16_t srcWidth,
                                                     uint16_t srcHeight);

#ifdef __cplusplus
}
#endif
