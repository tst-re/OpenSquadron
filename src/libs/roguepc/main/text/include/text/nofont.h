#pragma once

/**
 * @file nofont.h
 * @brief TEXT module -- the built-in fixed "NoFont" glyph renderer.
 *
 * The font-resource-free fallback path of the text engine: it blits 1-bpp
 * glyphs from the built-in @ref text_FontData_639C08 table straight into a
 * raw 8-bpp pixel buffer (no ANIMRES). Used whenever a draw call gets a NULL
 * font.
 *
 * Namespace prefix: text_
 * Original source file: F:\btm\INSANE\source\TEXT\Text.c
 */

#ifdef __cplusplus
extern "C" {
#endif

struct insane_bitmap;  /**< @see insane/bitmap.h */
struct rect_xywh;      /**< @see rect/rect.h */

/** Built-in 1-bpp font blob (1544 bytes): dword glyph-offset table read as
 *  ((int *)blob)[ch + 1], then per glyph { width, height, 2 unused bytes,
 *  MSB-first bitstream }. Original: text_FontData (0x639C08). */
extern unsigned char text_FontData_639C08[1544];
/** Tab stop width in pixels (20). Original: text_TabWidth (0x639C04). */
extern int text_TabWidth_639C04;
/** When set, '^' is drawn as a glyph instead of starting markup.
 *  Original: text_CaretIsGlyph (0x6CFC64). */
extern int text_CaretIsGlyph_6CFC64;

/**
 * @brief Blits one glyph of the built-in 1-bpp font.
 * @param pixels Bitmap pixel base (8 bpp).
 * @param x Left x.
 * @param y Top y.
 * @param fgColor Colour of set bits.
 * @param bgColor Colour of clear bits.
 * @param stride Bytes per row.
 * @param charCode Character code.
 * @return Glyph width in pixels (0 = no glyph).
 * @details Set bits write @p fgColor, clear bits @p bgColor. The offset table has entries for codes
 *          0..127 only; higher codes read glyph bits as offsets.
 */
unsigned char __cdecl text_DrawCharNoFont_555C00(unsigned char *pixels, int x, int y,
                                                 char fgColor, char bgColor, int stride,
                                                 unsigned char charCode);

/**
 * @brief Draws one marked-up line with the built-in 1-bpp font.
 * @param dstBitmap Destination bitmap (8-bit; width is used as stride).
 * @param clipRect Clip rectangle, NULL = whole bitmap.
 * @param x Pen x.
 * @param y Pen y.
 * @param currentColor Glyph colour (low byte used).
 * @param bgColor Background colour of the glyph cells (low byte).
 * @param str Line text.
 * @param maxLen Maximum bytes to read.
 * @details Lines that do not fit vertically (y + 5 >= clip bottom) are skipped. Markup is skipped, TAB
 *          tabs to @ref text_TabWidth_639C04, CR and 0xFE are ignored; drawing stops at the right clip
 *          edge or at the first byte > 0x7E.
 */
void __cdecl text_DrawLineNoFont_55587D(struct insane_bitmap *dstBitmap, struct rect_xywh *clipRect,
                                        int x, int y, int *currentColor, int bgColor,
                                        unsigned char *str, int maxLen);

#ifdef __cplusplus
}
#endif
