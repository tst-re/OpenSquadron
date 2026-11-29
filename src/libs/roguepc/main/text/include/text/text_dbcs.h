#pragma once

/**
 * @file text_dbcs.h
 * @brief DBCS (double-byte character set) glyph lookup for the Japanese
 *        (Shift-JIS), Korean (KS X 1001), and Traditional Chinese (Big5)
 *        foreign-font code paths.
 *
 * Three pure bit-arithmetic conversions -- no lookup tables in .rdata,
 * despite the "conversion lookup tables" expectation: the SJIS<->JIS and
 * JIS->glyph-index steps are closed-form formulas in the original binary,
 * confirmed against the original code.
 *
 * Namespace prefix: text_
 * Original source file: Text.c (F:\btm\INSANE\source\TEXT\Text.c)
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Module globals (defined in text_dbcs_globals.c)                    */
/* ------------------------------------------------------------------ */

/** @brief DBCS glyph cell width in pixels (mode-1 Korean grid). Used by
 *  @ref text_LookupDBCSGlyph_5563F5. Original: 0x63A3B4. */
extern int text_DBCSGlyphWidth_63A3B4;

/** @brief DBCS glyph cell height in pixels (mode-1 Korean grid). Used by
 *  @ref text_LookupDBCSGlyph_5563F5. Original: 0x63A3B8. */
extern int text_DBCSGlyphHeight_63A3B8;

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

/**
 * @brief Calculate the byte offset of a DBCS glyph in font data.
 * @param mode Code page (0 = Shift-JIS, 1 = Korean, 2 = Big5).
 * @param leadByte DBCS lead byte.
 * @param trailByte DBCS trail byte.
 * @return Byte offset into glyph data.
 * @details Mode 0 (Shift-JIS): converts SJIS -> JIS -> glyph index, 32 bytes/glyph (via @ref
 *          text_SJIStoJIS_556531 + @ref text_JIStoGlyphIndex_5565DC). Mode 1 (Korean KS X 1001): 94x94
 *          grid, skips a 4-byte header. Mode 2 (Big5): linear offset from a 0xA440 base, with a gap
 *          between the two trail-byte ranges.
 */
int __cdecl text_LookupDBCSGlyph_5563F5(int mode, unsigned char leadByte, unsigned char trailByte);

/**
 * @brief Convert a Shift-JIS code to a JIS X 0208 code.
 * @param sjisCode 16-bit Shift-JIS character code.
 * @return 16-bit JIS X 0208 character code.
 * @details Standard SJIS-to-JIS conversion: splits the lead byte into a row (high byte) and adjusts the
 *          trail byte into a column (low byte).
 */
unsigned int __cdecl text_SJIStoJIS_556531(unsigned int sjisCode);

/**
 * @brief Convert a JIS X 0208 code to a linear glyph index.
 * @param jisCode 16-bit JIS X 0208 character code.
 * @return Linear glyph index (caller multiplies by 32 for the byte offset -- see @ref
 *         text_LookupDBCSGlyph_5563F5).
 * @details Maps JIS code points to sequential glyph indices in the font bitmap. Three ranges: symbols
 *          (< 0x2000), Level 1 kanji (0x2000-0x2FFF), and Level 2 kanji (>= 0x3000), each with a
 *          different bit-packing layout.
 */
unsigned int __cdecl text_JIStoGlyphIndex_5565DC(unsigned int jisCode);

#ifdef __cplusplus
}
#endif
