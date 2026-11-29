/**
 * @file text_dbcs.c
 * @brief Faithful 1:1 ports of the DBCS (double-byte character set) glyph
 *        lookup helpers: SJIS->JIS conversion, JIS->glyph-index mapping,
 *        and the combined per-mode glyph-offset lookup used by the
 *        DBCS glyph renderer @c text_DrawDBCSChar_555E40.
 *
 * Covers:
 *   - text_LookupDBCSGlyph_5563F5 (per-mode glyph byte-offset lookup)
 *   - text_SJIStoJIS_556531       (Shift-JIS -> JIS X 0208)
 *   - text_JIStoGlyphIndex_5565DC (JIS X 0208 -> linear glyph index)
 *
 * All three closed-form bit-arithmetic conversions -- no .rdata lookup
 * tables are involved (verified against the exported pseudocode).
 *
 * Original source file: Text.c (F:\btm\INSANE\source\TEXT\Text.c)
 */

#include "text/text_dbcs.h"

/* ------------------------------------------------------------------ */
/*  text_SJIStoJIS_556531 (0x556531)                                   */
/* ------------------------------------------------------------------ */

unsigned int __cdecl text_SJIStoJIS_556531(unsigned int sjisCode)
{
    unsigned int jis;

    if (sjisCode < 0xE000)
        jis = 2 * (sjisCode & 0x7F00) + 7936;
    else
        jis = 2 * (sjisCode & 0x1F00) + 24320;
    /* the column adjustment uses only the low byte of the code
     * (0x556577 `and edx, 0FFh`) */
    if ((unsigned char)sjisCode < 0x1Fu)
        return jis + (unsigned char)sjisCode + 225;
    if ((unsigned char)sjisCode >= 0x9Fu)
        return jis + (unsigned char)sjisCode + 130;
    if ((unsigned char)sjisCode >= 0x7Fu)
        return jis + (unsigned char)sjisCode - 32;
    return jis + (unsigned char)sjisCode - 31;
}

/* ------------------------------------------------------------------ */
/*  text_JIStoGlyphIndex_5565DC (0x5565DC)                             */
/* ------------------------------------------------------------------ */

unsigned int __cdecl text_JIStoGlyphIndex_5565DC(unsigned int jisCode)
{
    unsigned int v2;
    unsigned int v3;
    int          v4;
    unsigned int v5;
    int          v6;

    if (jisCode >= 0x2000) {
        if (jisCode >= 0x3000) {
            v3 = jisCode & 0x60;
            if ((jisCode & 0x60) != 0)
                v3 = 16 * (v3 - 32) + 6 * (((jisCode - 12288) & 0xF000) >> 4) + 1024;
            v2 = ((jisCode >> 3) & 0x1E0) + v3;
            if (v2 >= 0x2000)
                v2 -= 1024;
        } else {
            v4 = 0;
            if (jisCode >= 0x2800 && ((jisCode >> 5) & 3) != 0)
                v4 = 256;
            v5 = jisCode & 0x7F;
            if (v5 >= 0x40) {
                if (v5 >= 0x60)
                    v6 = 256;
                else
                    v6 = 512;
            } else {
                v6 = 0;
            }
            v2 = (unsigned int)(v6 + (int)((jisCode >> 3) & 0x3E0) - v4);
        }
    } else {
        jisCode %= 0x1000u;
        v2 = (jisCode >> 3) & 0xFFE0;
    }
    return (jisCode & 0x1F) + v2;
}

/* ------------------------------------------------------------------ */
/*  text_LookupDBCSGlyph_5563F5 (0x5563F5)                             */
/* ------------------------------------------------------------------ */

int __cdecl text_LookupDBCSGlyph_5563F5(int mode, unsigned char leadByte, unsigned char trailByte)
{
    unsigned int v3;
    unsigned int jisCode;
    unsigned int sjisCode;

    jisCode = 0;
    if (mode) {
        if (mode == 1) {
            return text_DBCSGlyphHeight_63A3B8
                 * ((text_DBCSGlyphWidth_63A3B4 + 7) >> 3)
                 * (94 * (leadByte - 176) + trailByte - 161)
                 + 4;
        } else if (mode == 2) {
            sjisCode = (unsigned int)(trailByte | (leadByte << 8));
            jisCode  = sjisCode - 42048;
            if (trailByte < 0x40u || trailByte > 0x7Eu) {
                if (trailByte >= 0xA1u && trailByte != 255)
                    return (int)(sjisCode - 42082);
            } else {
                return (int)(sjisCode - 42048);
            }
        }
    } else {
        if (leadByte == 253)
            leadByte = 0;
        v3 = text_SJIStoJIS_556531((unsigned int)(trailByte | (leadByte << 8)));
        return 32 * (int)text_JIStoGlyphIndex_5565DC(v3);
    }
    return (int)jisCode;
}
