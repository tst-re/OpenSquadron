/**
 * @file text_draw.c
 * @brief TEXT module -- marked-up text rendering: the multi-line word-wrap /
 *        alignment orchestrator text_DrawText, its printf-style wrapper
 *        text_DrawTextf, the single-line renderer text_DrawLine (glyphs go
 *        through the ANIMRES service) and the DBCS glyph renderer.
 *
 * Original source file: F:\btm\INSANE\source\TEXT\Text.c
 */

#include <stdarg.h>  /* va_list */
#include <stdint.h>
#include <stdio.h>   /* sscanf, vsprintf */
#include <stdlib.h>  /* _byteswap_ulong */
#include <string.h>  /* strlen */

#include "insane/bitmap.h"  /* struct insane_bitmap, bitmap_FillRect_530830 */
#include "text/font.h"
#include "text/nofont.h"    /* text_DrawLineNoFont, text_TabWidth, text_CaretIsGlyph */
#include "text/text_dbcs.h" /* text_LookupDBCSGlyph, text_DBCSGlyphWidth/Height */

/* ------------------------------------------------------------------ */
/*  Module data (Text.c .data / .bss).                                 */
/* ------------------------------------------------------------------ */

/** One-space string measured for an empty wrapped line (0x63A3AC). */
char text_SpaceStr_63A3AC[2] = " ";
/** "%lx" -- the ^rXXXXXXXX hex-colour sscanf format (0x63A3B0). */
char text_FmtHex8_63A3B0[4] = { '%', 'l', 'x', '\0' };
/** vsprintf target of text_DrawTextf (0x6CFA58). */
char text_FormatBuffer_6CFA58[516];

/* ------------------------------------------------------------------ */
/*  Multi-line render (word-wrap / alignment orchestrator).            */
/* ------------------------------------------------------------------ */

int __cdecl text_DrawText_554350(struct text_font *font, struct insane_bitmap *dstBitmap,
                                 struct rect_xywh *clipRect, int x, int y, int color,
                                 int blitMode, int flags, struct rect_xywh *boundsRect, char *str)
{
    int               lineHeight;
    int               spaceHeight;
    /* One frame array: lineMetrics[k + 1] = height of line k,
     * lineMetrics[k + 1502] = byte length of line k. */
    int               lineMetrics[3003];
    int               wordStart;
    struct rect_xywh  defaultBounds;
    int               wordEnd;
    int               pos;
    struct text_font *curFont;
    int               wordWidth;
    struct rect_xywh  defaultClip;
    int               gapWidth;
    int               lineWidth;
    int               currentColor;
    int               maxLineWidth;
    int               lineStarts[1501];
    int               strLength;
    int               totalHeight;
    int               lineCount;
    int               lineWidths[1501];
    int               measuredWidth;
    int               boundsWidth;

    curFont = font;
    currentColor = color;
    if (!str)
        return y;
    text_CaretIsGlyph_6CFC64 = flags & 0x80;
    if (curFont == (struct text_font *)-1)
        curFont = text_DefaultFontList_6CFC60;
    strLength = (int)strlen(str);
    if (!clipRect)
    {
        defaultClip.y = 0;
        defaultClip.x = 0;
        defaultClip.width = dstBitmap->width;
        defaultClip.height = dstBitmap->height;
        clipRect = &defaultClip;
    }
    if (!boundsRect)
    {
        defaultBounds.y = 0;
        defaultBounds.x = 0;
        defaultBounds.width = dstBitmap->width;
        defaultBounds.height = dstBitmap->height;
        boundsRect = &defaultBounds;
    }
    text_CurrentFont_6CF9E0 = curFont;
    if ((flags & 4) != 0)
    {
        boundsWidth = boundsRect->width;
        lineWidth = 0;
        wordWidth = 0;
        totalHeight = 0;
        lineCount = 0;
        lineStarts[0] = 0;
        pos = -1;
        while (pos < strLength)
        {
            for (wordStart = pos + 1; str[wordStart] == 32 || str[wordStart] == -2; ++wordStart)
                ;
            if (pos < 0)
                gapWidth = 0;
            else
                gapWidth = text_MeasureWidth_553878(text_CurrentFont_6CF9E0, (unsigned char *)&str[pos],
                                                    wordStart - pos);
            for (wordEnd = wordStart;
                 str[wordEnd] != 32 && str[wordEnd] != -2 && str[wordEnd] && str[wordEnd] != 10
                 && wordEnd < strLength;
                 ++wordEnd)
            {
                ;
            }
            if (wordEnd <= wordStart)
                wordWidth = 0;
            else
                wordWidth = text_MeasureWidth_553878(text_CurrentFont_6CF9E0,
                                                     (unsigned char *)&str[wordStart],
                                                     wordEnd - wordStart);
            if (wordWidth + gapWidth + lineWidth > boundsWidth && lineWidth)
            {
                if (lineCount < 1500)
                {
                    lineWidths[lineCount] = lineWidth;
                    lineMetrics[lineCount + 1502] = pos - lineStarts[lineCount];
                    ++lineCount;
                }
                lineWidth = wordWidth;
                lineStarts[lineCount] = wordStart;
            }
            else
            {
                lineWidth += wordWidth + gapWidth;
            }
            pos = wordEnd;
            if (str[wordEnd] != 32 && str[pos] != -2)
            {
                if (lineCount < 1500)
                {
                    lineWidths[lineCount] = lineWidth;
                    lineMetrics[lineCount + 1502] = pos - lineStarts[lineCount];
                    lineStarts[++lineCount] = pos + 1;
                }
                lineWidth = 0;
            }
        }
        if (lineWidth && lineCount < 1500)
        {
            lineWidths[lineCount] = lineWidth;
            lineMetrics[lineCount + 1502] = pos - lineStarts[lineCount];
            ++lineCount;
        }
        text_CurrentFont_6CF9E0 = curFont;
        totalHeight = 0;
        maxLineWidth = 0;
        for (pos = 0; pos < lineCount; ++pos)
        {
            if (lineWidths[pos] > maxLineWidth)
                maxLineWidth = lineWidths[pos];
            lineHeight = text_MeasureHeight_553F04(text_CurrentFont_6CF9E0,
                                                   (unsigned char *)&str[lineStarts[pos]],
                                                   lineMetrics[pos + 1502]);
            lineMetrics[pos + 1] = lineHeight;
            if (!lineMetrics[pos + 1] && pos < lineCount - 1)
            {
                /* empty wrapped line: height of the one-space string (0x55484A) */
                spaceHeight = text_MeasureHeight_553F04(text_CurrentFont_6CF9E0,
                                                        (unsigned char *)text_SpaceStr_63A3AC, 1);
                lineMetrics[pos + 1] = spaceHeight;
            }
            totalHeight += lineMetrics[pos + 1];
        }
        /* Half the last line's height; with no line this reads lineMetrics[0],
         * which is never written (original behaviour, kept). */
        totalHeight += lineMetrics[lineCount] / 2;
        if ((flags & 0x40) != 0)
            y -= totalHeight / 2;
        if ((flags & 0x104) != 0x104)
        {
            if (totalHeight + y > boundsRect->height + boundsRect->y)
                y = boundsRect->height + boundsRect->y - totalHeight;
            if (y < boundsRect->y)
                y = boundsRect->y;
        }
        text_CurrentFont_6CF9E0 = curFont;
        if ((flags & 1) != 0)
        {
            if (maxLineWidth / 2 + x > boundsRect->width + boundsRect->x)
                x = boundsRect->width + boundsRect->x - maxLineWidth / 2;
            if (x - maxLineWidth / 2 < boundsRect->x)
                x = maxLineWidth / 2 + boundsRect->x;
            for (pos = 0; pos < lineCount; ++pos)
            {
                if (y <= boundsRect->height + boundsRect->y)
                    text_DrawLine_555230(text_CurrentFont_6CF9E0, dstBitmap, clipRect,
                                         x - lineWidths[pos] / 2, y, (char)flags, color, blitMode,
                                         &currentColor, (unsigned char *)&str[lineStarts[pos]],
                                         lineMetrics[pos + 1502]);
                y += lineMetrics[pos + 1];
            }
        }
        else if ((flags & 2) != 0)
        {
            if (x > boundsRect->width + boundsRect->x)
                x = boundsRect->width + boundsRect->x;
            if (x - maxLineWidth < boundsRect->x)
                x = maxLineWidth + boundsRect->x;
            for (pos = 0; pos < lineCount; ++pos)
            {
                if (y <= boundsRect->height + boundsRect->y)
                    text_DrawLine_555230(text_CurrentFont_6CF9E0, dstBitmap, clipRect,
                                         x - lineWidths[pos], y, (char)flags, color, blitMode,
                                         &currentColor, (unsigned char *)&str[lineStarts[pos]],
                                         lineMetrics[pos + 1502]);
                y += lineMetrics[pos + 1];
            }
        }
        else
        {
            if (maxLineWidth + x > boundsRect->width + boundsRect->x)
                x = boundsRect->width + boundsRect->x - maxLineWidth;
            if (x < boundsRect->x)
                x = boundsRect->x;
            for (pos = 0; pos < lineCount; ++pos)
            {
                if (y <= boundsRect->height + boundsRect->y)
                    text_DrawLine_555230(text_CurrentFont_6CF9E0, dstBitmap, clipRect,
                                         x, y, (char)flags, color, blitMode,
                                         &currentColor, (unsigned char *)&str[lineStarts[pos]],
                                         lineMetrics[pos + 1502]);
                y += lineMetrics[pos + 1];
            }
        }
    }
    else
    {
        if ((flags & 0x40) != 0)
            y -= text_MeasureHeight_553F04(curFont, (unsigned char *)str, strLength) / 2;
        wordStart = 0;
        if ((flags & 1) != 0)
        {
            for (pos = 0; pos <= strLength; ++pos)
            {
                if (str[pos] == 10 || !str[pos])
                {
                    measuredWidth = text_MeasureWidth_553878(curFont, (unsigned char *)&str[wordStart],
                                                             pos - wordStart);
                    if (y <= boundsRect->height + boundsRect->y)
                        text_DrawLine_555230(curFont, dstBitmap, clipRect, x - measuredWidth / 2, y,
                                             (char)flags, color, blitMode, &currentColor,
                                             (unsigned char *)&str[wordStart], pos - wordStart);
                    y += text_MeasureHeight_553F04(curFont, (unsigned char *)&str[wordStart], pos - wordStart);
                    curFont = text_CurrentFont_6CF9E0;
                    wordStart = pos + 1;
                }
            }
        }
        else if ((flags & 2) != 0)
        {
            for (pos = 0; pos <= strLength; ++pos)
            {
                if (str[pos] == 10 || !str[pos])
                {
                    measuredWidth = text_MeasureWidth_553878(curFont, (unsigned char *)&str[wordStart],
                                                             pos - wordStart);
                    if (y <= boundsRect->height + boundsRect->y)
                        text_DrawLine_555230(curFont, dstBitmap, clipRect, x - measuredWidth, y,
                                             (char)flags, color, blitMode, &currentColor,
                                             (unsigned char *)&str[wordStart], pos - wordStart);
                    y += text_MeasureHeight_553F04(curFont, (unsigned char *)&str[wordStart], pos - wordStart);
                    curFont = text_CurrentFont_6CF9E0;
                    wordStart = pos + 1;
                }
            }
        }
        else
        {
            for (pos = 0; pos <= strLength; ++pos)
            {
                if (str[pos] == 10 || !str[pos])
                {
                    /* the left-aligned path draws the line before the bounds
                     * test; only y stops advancing (original behaviour, kept) */
                    text_DrawLine_555230(curFont, dstBitmap, clipRect, x, y, (char)flags, color,
                                         blitMode, &currentColor, (unsigned char *)&str[wordStart],
                                         pos - wordStart);
                    if (y <= boundsRect->height + boundsRect->y)
                        y += text_MeasureHeight_553F04(curFont, (unsigned char *)&str[wordStart],
                                                       pos - wordStart);
                    curFont = text_CurrentFont_6CF9E0;
                    wordStart = pos + 1;
                }
            }
        }
    }
    text_CaretIsGlyph_6CFC64 = 0;
    return y;
}

int __cdecl text_DrawTextf_5551CA(struct text_font *font, struct insane_bitmap *dstBitmap,
                                  struct rect_xywh *clipRect, int x, int y, int color,
                                  int blitMode, int flags, struct rect_xywh *boundsRect,
                                  char *format, ...)
{
    va_list args;

    if (!format)
        return y;
    va_start(args, format);
    vsprintf(text_FormatBuffer_6CFA58, format, args);
    va_end(args);
    return text_DrawText_554350(font, dstBitmap, clipRect, x, y, color, blitMode, flags,
                                boundsRect, text_FormatBuffer_6CFA58);
}

/* ------------------------------------------------------------------ */
/*  Single-line render.                                                */
/* ------------------------------------------------------------------ */

int __cdecl text_DrawLine_555230(struct text_font *font, struct insane_bitmap *dstBitmap,
                                 struct rect_xywh *clipRect, int x, int y, char flags,
                                 int defaultColor, int blitMode, int *currentColor,
                                 unsigned char *str, int maxLen)
{
    int           prevMaxLen;
    unsigned char trailByte;
    int           colorIndex;
    unsigned char savedByte;
    int16_t       glyphWidth;
    int           startX;
    int           lineHeight;
    int           fontIndex;
    unsigned char ch;

    startX = x;
    text_CurrentFont_6CF9E0 = font;
    if (!font)
    {
        text_DrawLineNoFont_55587D(dstBitmap, clipRect, x, y, currentColor, blitMode, str, maxLen);
        return 6;
    }
    lineHeight = text_CurrentFont_6CF9E0->lineHeight;
    while (1)
    {
        ch = *str++;
        if (!ch)
            break;
        prevMaxLen = maxLen--;
        if (prevMaxLen <= 0)
            break;
        if (ch == 94 && text_CaretIsGlyph_6CFC64)
            goto LABEL_75;
        if (ch != 94 || *str)
        {
            if (ch == 94 && *str == 94)
            {
                ++str;
                --maxLen;
LABEL_75:
                if (text_CurrentFont_6CF9E0->totalFrames > ch)
                {
                    glyphWidth = (int16_t)text_AnimResService_6CF9DC->GetFrameWidth(
                                     text_CurrentFont_6CF9E0->animHandle, ch);
                    /* glyph height truncated to 16 bits (0x5557CA), bitmap
                     * height read as a 16-bit value (0x5557E2) */
                    if ((int16_t)text_AnimResService_6CF9DC->GetFrameHeight(
                            text_CurrentFont_6CF9E0->animHandle, ch) + y > 0
                        && y < (int16_t)dstBitmap->height)
                    {
                        if ((flags & 0x10) != 0)
                            /* EBX is never read: the usercall pass-through is dropped. */
                            bitmap_FillRect_530830(dstBitmap, clipRect, x, y, glyphWidth,
                                                   text_CurrentFont_6CF9E0->lineHeight,
                                                   blitMode);
                        text_AnimResService_6CF9DC->Render(
                            text_CurrentFont_6CF9E0->animHandle,
                            dstBitmap,
                            clipRect,
                            x,
                            y,
                            (unsigned int)*currentColor,
                            blitMode,
                            ch,
                            2,
                            (char *)(str - 1));   /* source byte of this glyph, read by the swe_link render hook */
                    }
                    x += glyphWidth;
                }
            }
            else if (ch == 94 && *str == 102)
            {
                maxLen -= 3;
                if (str[1])
                {
                    if (str[2])
                    {
                        /* ^fNN digits are sign-extended bytes (movsx at 0x555385) */
                        fontIndex = 10 * ((signed char)str[1] - 48) + (signed char)str[2] - 48;
                        str += 3;
                        while (text_CurrentFont_6CF9E0->fontIndex)
                            text_CurrentFont_6CF9E0 = (struct text_font *)text_CurrentFont_6CF9E0->node.prev;
                        if (fontIndex)
                        {
                            for (text_CurrentFont_6CF9E0 = (struct text_font *)text_CurrentFont_6CF9E0->node.next;
                                 text_CurrentFont_6CF9E0->fontIndex != fontIndex && text_CurrentFont_6CF9E0->fontIndex;
                                 text_CurrentFont_6CF9E0 = (struct text_font *)text_CurrentFont_6CF9E0->node.next)
                            {
                                ;
                            }
                        }
                        if (lineHeight < text_CurrentFont_6CF9E0->lineHeight)
                            lineHeight = text_CurrentFont_6CF9E0->lineHeight;
                    }
                    else
                    {
                        str += 2;
                    }
                }
                else
                {
                    ++str;
                }
            }
            else if (ch == 94 && *str == 99)
            {
                maxLen -= 4;
                if (str[1])
                {
                    if (str[2])
                    {
                        if (str[3])
                        {
                            /* ^cNNN digits are sign-extended bytes */
                            if (10 * ((signed char)str[2] - 48) + 100 * ((signed char)str[1] - 48)
                                + (signed char)str[3] - 48 >= 256)
                                colorIndex = defaultColor;
                            else
                                colorIndex = 10 * ((signed char)str[2] - 48) + 100 * ((signed char)str[1] - 48)
                                           + (signed char)str[3] - 48;
                            *currentColor = colorIndex;
                            str += 4;
                        }
                        else
                        {
                            str += 3;
                        }
                    }
                    else
                    {
                        str += 2;
                    }
                }
                else
                {
                    ++str;
                }
            }
            else if (ch == 94 && *str == 114)
            {
                maxLen -= 9;
                if (str[1])
                {
                    if (str[2])
                    {
                        if (str[3])
                        {
                            if (str[4])
                            {
                                if (str[5])
                                {
                                    if (str[6])
                                    {
                                        if (str[7])
                                        {
                                            if (str[8])
                                            {
                                                savedByte = str[9];
                                                str[9] = 0;
                                                sscanf((const char *)str + 1, text_FmtHex8_63A3B0,
                                                       (unsigned long *)currentColor);
                                                *currentColor = (int)_byteswap_ulong((unsigned long)*currentColor);
                                                str[9] = savedByte;
                                                str += 9;
                                            }
                                            else
                                            {
                                                str += 8;
                                            }
                                        }
                                        else
                                        {
                                            str += 7;
                                        }
                                    }
                                    else
                                    {
                                        str += 6;
                                    }
                                }
                                else
                                {
                                    str += 5;
                                }
                            }
                            else
                            {
                                str += 4;
                            }
                        }
                        else
                        {
                            str += 3;
                        }
                    }
                    else
                    {
                        str += 2;
                    }
                }
                else
                {
                    ++str;
                }
            }
            else if (ch == 94 && *str == 108)
            {
                ++str;
                --maxLen;
            }
            else if (ch != 13 && ch != 254)
            {
                if (ch == 9)
                {
                    x += text_TabWidth_639C04 - (x - startX) % text_TabWidth_639C04;
                }
                else
                {
                    if (!text_DBCSFontData_6CFC5C
                        || !*str
                        || !text_IsLeadByte_556335(ch, text_DBCSMode_639BC0)
                        || (*(str - 2) == 108 && *(str - 3) == 94))
                    {
                        goto LABEL_75;
                    }
                    --maxLen;
                    trailByte = *str++;
                    text_DrawDBCSChar_555E40((unsigned char *)text_DBCSFontData_6CFC5C,
                                             text_DBCSMode_639BC0, dstBitmap, clipRect, x, y,
                                             currentColor, (short)blitMode, flags, ch, trailByte);
                    x += text_DBCSCharWidth_639BC4;
                }
            }
        }
    }
    return lineHeight + 1;
}

/* ------------------------------------------------------------------ */
/*  DBCS glyph draw.                                                   */
/* ------------------------------------------------------------------ */

void __cdecl text_DrawDBCSChar_555E40(unsigned char *fontData, int dbcsMode,
                                      struct insane_bitmap *dstBitmap, struct rect_xywh *clipRect,
                                      int x, int y, int *currentColor, short blitMode, char flags,
                                      unsigned char leadByte, unsigned char trailByte)
{
    int            rowsLeft;
    unsigned char *dstRow;
    unsigned char *glyphRow;
    int16_t        rowBits;
    int            glyphOffset;

    glyphOffset = text_LookupDBCSGlyph_5563F5(dbcsMode, leadByte, trailByte);
    if ((clipRect
         && x >= clipRect->x
         && x + text_DBCSGlyphWidth_63A3B4 + 1 <= clipRect->width + clipRect->x
         && y >= clipRect->y
         && y + text_DBCSGlyphHeight_63A3B8 + 1 <= clipRect->height + clipRect->y)
        || (!clipRect
            && x >= 0
            && (unsigned int)(x + text_DBCSGlyphWidth_63A3B4 + 1) <= (unsigned int)dstBitmap->width
            && y >= 0
            && (unsigned int)(y + text_DBCSGlyphHeight_63A3B8 + 1) <= (unsigned int)dstBitmap->height))
    {
        glyphRow = &fontData[glyphOffset];
        dstRow = (unsigned char *)dstBitmap->pixels + dstBitmap->width * y + x;
        if ((flags & 0x10) != 0)
            /* EBX is never read: the usercall pass-through is dropped. */
            bitmap_FillRect_530830(dstBitmap, clipRect, x, y, text_DBCSGlyphWidth_63A3B4 + 1,
                                   text_DBCSGlyphHeight_63A3B8 + 1, blitMode);
        if ((flags & 0x20) != 0)
        {
            rowsLeft = text_DBCSGlyphHeight_63A3B8;
            while (rowsLeft--)
            {
                rowBits = *(int16_t *)glyphRow;
                if ((rowBits & 0x80) != 0)   { dstRow[0]  = *(unsigned char *)currentColor; dstRow[1]  = 0; }
                if ((rowBits & 0x40) != 0)   { dstRow[1]  = *(unsigned char *)currentColor; dstRow[2]  = 0; }
                if ((rowBits & 0x20) != 0)   { dstRow[2]  = *(unsigned char *)currentColor; dstRow[3]  = 0; }
                if ((rowBits & 0x10) != 0)   { dstRow[3]  = *(unsigned char *)currentColor; dstRow[4]  = 0; }
                if ((rowBits & 8) != 0)      { dstRow[4]  = *(unsigned char *)currentColor; dstRow[5]  = 0; }
                if ((rowBits & 4) != 0)      { dstRow[5]  = *(unsigned char *)currentColor; dstRow[6]  = 0; }
                if ((rowBits & 2) != 0)      { dstRow[6]  = *(unsigned char *)currentColor; dstRow[7]  = 0; }
                if ((rowBits & 1) != 0)      { dstRow[7]  = *(unsigned char *)currentColor; dstRow[8]  = 0; }
                if (rowBits < 0)             { dstRow[8]  = *(unsigned char *)currentColor; dstRow[9]  = 0; }
                if ((rowBits & 0x4000) != 0) { dstRow[9]  = *(unsigned char *)currentColor; dstRow[10] = 0; }
                if ((rowBits & 0x2000) != 0) { dstRow[10] = *(unsigned char *)currentColor; dstRow[11] = 0; }
                if ((rowBits & 0x1000) != 0) { dstRow[11] = *(unsigned char *)currentColor; dstRow[12] = 0; }
                if ((rowBits & 0x800) != 0)  { dstRow[12] = *(unsigned char *)currentColor; dstRow[13] = 0; }
                if ((rowBits & 0x400) != 0)  { dstRow[13] = *(unsigned char *)currentColor; dstRow[14] = 0; }
                if ((rowBits & 0x200) != 0)  { dstRow[14] = *(unsigned char *)currentColor; dstRow[15] = 0; }
                if ((rowBits & 0x100) != 0)  { dstRow[15] = *(unsigned char *)currentColor; dstRow[16] = 0; }
                dstRow += dstBitmap->width;
                glyphRow += 2;
            }
        }
        else
        {
            rowsLeft = text_DBCSGlyphHeight_63A3B8;
            while (rowsLeft--)
            {
                rowBits = *(int16_t *)glyphRow;
                if ((rowBits & 0x80) != 0)
                    dstRow[0] = *(unsigned char *)currentColor;
                if ((rowBits & 0x40) != 0)
                    dstRow[1] = *(unsigned char *)currentColor;
                if ((rowBits & 0x20) != 0)
                    dstRow[2] = *(unsigned char *)currentColor;
                if ((rowBits & 0x10) != 0)
                    dstRow[3] = *(unsigned char *)currentColor;
                if ((rowBits & 8) != 0)
                    dstRow[4] = *(unsigned char *)currentColor;
                if ((rowBits & 4) != 0)
                    dstRow[5] = *(unsigned char *)currentColor;
                if ((rowBits & 2) != 0)
                    dstRow[6] = *(unsigned char *)currentColor;
                if ((rowBits & 1) != 0)
                    dstRow[7] = *(unsigned char *)currentColor;
                if (rowBits < 0)
                    dstRow[8] = *(unsigned char *)currentColor;
                if ((rowBits & 0x4000) != 0)
                    dstRow[9] = *(unsigned char *)currentColor;
                if ((rowBits & 0x2000) != 0)
                    dstRow[10] = *(unsigned char *)currentColor;
                if ((rowBits & 0x1000) != 0)
                    dstRow[11] = *(unsigned char *)currentColor;
                if ((rowBits & 0x800) != 0)
                    dstRow[12] = *(unsigned char *)currentColor;
                if ((rowBits & 0x400) != 0)
                    dstRow[13] = *(unsigned char *)currentColor;
                if ((rowBits & 0x200) != 0)
                    dstRow[14] = *(unsigned char *)currentColor;
                if ((rowBits & 0x100) != 0)
                    dstRow[15] = *(unsigned char *)currentColor;
                dstRow += dstBitmap->width;
                glyphRow += 2;
            }
        }
    }
}
