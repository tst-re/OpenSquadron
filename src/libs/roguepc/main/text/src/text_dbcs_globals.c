/**
 * @file text_dbcs_globals.c
 * @brief New text-owned globals for the DBCS glyph-lookup slice
 *        (text_dbcs.c).
 *
 * Both globals are declared "untyped" (4-byte guess) in the raw .data
 * export at their address, but the exported pseudocode for
 * text_LookupDBCSGlyph_5563F5 resolves them to @c int in that function's
 * own context (export trailer: "using guessed type int
 * text_DBCSGlyphWidth_63A3B4" / "...Height_63A3B8") -- the initial byte
 * pattern (0x10 0x00 0x00 0x00, little-endian) is consistent with either
 * reading, so @c int with initial value 16 is used here.
 *
 * Original source file: Text.c (F:\btm\INSANE\source\TEXT\Text.c)
 */

#include "text/text_dbcs.h"

/** @brief DBCS glyph cell width in pixels (mode-1 Korean grid).
 *  Original: 0x63A3B4 (.data, initial value 0x10 = 16). */
int text_DBCSGlyphWidth_63A3B4 = 16;

/** @brief DBCS glyph cell height in pixels (mode-1 Korean grid).
 *  Original: 0x63A3B8 (.data, initial value 0x10 = 16). */
int text_DBCSGlyphHeight_63A3B8 = 16;
