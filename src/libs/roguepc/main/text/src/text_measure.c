/**
 * @file text_measure.c
 * @brief TEXT module -- marked-up string measurement (width / height and
 *        their full-string wrappers) and the DBCS lead-byte test.
 *
 * Original source file: F:\btm\INSANE\source\TEXT\Text.c
 */

#include <stdint.h>

#include "text/font.h"
#include "text/nofont.h"  /* text_TabWidth_639C04, text_CaretIsGlyph_6CFC64 */

/* ------------------------------------------------------------------ */
/*  DBCS lead-byte test.                                               */
/* ------------------------------------------------------------------ */

int __cdecl text_IsLeadByte_556335(unsigned char ch, int mode)
{
    if (mode)
    {
        if (mode == 1)
            return ch >= 0xB0u && ch <= 0xD0u;
        else
            return mode == 2 && ch >= 0xA0u;
    }
    else
    {
        return (ch >= 0x80u && ch <= 0x9Fu) || (ch >= 0xE0u && ch <= 0xFCu);
    }
}

/* ------------------------------------------------------------------ */
/*  Measurement.                                                       */
/* ------------------------------------------------------------------ */

int __cdecl text_MeasureWidthFull_55385E(struct text_font *font, unsigned char *str)
{
    return text_MeasureWidth_553878(font, str, 100000);
}

int __cdecl text_MeasureWidth_553878(struct text_font *font, unsigned char *str, int maxLen)
{
    int               prevMaxLen;
    int               maxWidth;
    struct text_font *curFont;
    int               fontIndex;
    unsigned char     ch;
    unsigned char     glyph;
    int               lineWidth;

    curFont = font;
    lineWidth = 0;
    maxWidth = 0;
    if (!maxLen)
        return 0;
    if (!str)
        return -105;
    if (font == (struct text_font *)-1)
        curFont = text_DefaultFontList_6CFC60;
    text_CurrentFont_6CF9E0 = curFont;
    if (!curFont)
    {
        while (1)
        {
            while (1)
            {
                ch = *str++;
                if (!ch || (prevMaxLen = maxLen, --maxLen, !prevMaxLen))
                {
                    if (lineWidth > maxWidth)
                        return lineWidth;
                    return maxWidth;
                }
                if (ch != '^' || !text_CaretIsGlyph_6CFC64)
                    break;
LABEL_51:
                lineWidth += 4;
            }
            if (ch != '^' || *str)
            {
                if (ch == '^' && *str == '^')
                {
                    ++str;
                    --maxLen;
                    goto LABEL_51;
                }
                if (ch == '^' && *str == 'f')
                {
                    if (str[1] && str[2])
                    {
                        str += 3;
                        maxLen -= 3;
                    }
                    else
                    {
                        maxLen = 0;
                    }
                }
                else if (ch == '^' && *str == 'c')
                {
                    if (str[1] && str[2] && str[3])
                    {
                        str += 4;
                        maxLen -= 4;
                    }
                    else
                    {
                        maxLen = 0;
                    }
                }
                else if (ch == '^' && *str == 'r')
                {
                    if (str[1] && str[2] && str[3] && str[4] && str[5] && str[6] && str[7] && str[8])
                    {
                        str += 9;
                        maxLen -= 9;
                    }
                    else
                    {
                        maxLen = 0;
                    }
                }
                else
                {
                    switch (ch)
                    {
                        case 0xAu:
                            /* reset only for a new maximum (original behaviour, kept) */
                            if (lineWidth > maxWidth)
                            {
                                maxWidth = lineWidth;
                                lineWidth = 0;
                            }
                            break;
                        case 9u:
                            lineWidth += text_TabWidth_639C04 - lineWidth % text_TabWidth_639C04;
                            break;
                        case 0xDu:
                        case 0xFEu:
                            break;
                        default:
                            goto LABEL_51;
                    }
                }
            }
        }
    }
    while (1)
    {
        glyph = *str++;
        if (!glyph)
            break;
        if (!maxLen--)
            break;
        if (glyph == 94 && text_CaretIsGlyph_6CFC64)
            goto LABEL_116;
        if (glyph != 94 || *str)
        {
            if (glyph == 94 && *str == 94)
            {
                ++str;
                --maxLen;
LABEL_116:
                if (text_CurrentFont_6CF9E0->totalFrames > glyph)
                    lineWidth += text_AnimResService_6CF9DC->GetFrameWidth(text_CurrentFont_6CF9E0->animHandle, glyph);
            }
            else if (glyph == 94 && *str == 102)
            {
                if (str[1] && str[2])
                {
                    /* ^fNN digits are sign-extended bytes (movsx at 0x553C1A) */
                    fontIndex = 10 * ((signed char)str[1] - 48) + (signed char)str[2] - 48;
                    str += 3;
                    maxLen -= 3;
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
                }
                else
                {
                    maxLen = 0;
                }
            }
            else if (glyph == 94 && *str == 99)
            {
                if (str[1] && str[2] && str[3])
                {
                    str += 4;
                    maxLen -= 4;
                }
                else
                {
                    maxLen = 0;
                }
            }
            else if (glyph == 94 && *str == 114)
            {
                if (str[1] && str[2] && str[3] && str[4] && str[5] && str[6] && str[7] && str[8])
                {
                    str += 9;
                    maxLen -= 9;
                }
                else
                {
                    maxLen = 0;
                }
            }
            else if (glyph == 94 && *str == 108)
            {
                ++str;
                --maxLen;
            }
            else if (glyph == 10)
            {
                /* reset only for a new maximum; a shorter line carries over
                 * (original behaviour, kept) */
                if (lineWidth > maxWidth)
                {
                    maxWidth = lineWidth;
                    lineWidth = 0;
                }
            }
            else if (glyph == 9)
            {
                lineWidth += text_TabWidth_639C04 - lineWidth % text_TabWidth_639C04;
            }
            else if (glyph != 13 && glyph != 254)
            {
                if (!text_DBCSFontData_6CFC5C
                    || !*str
                    || !text_IsLeadByte_556335(glyph, text_DBCSMode_639BC0)
                    || (*(str - 2) == 108 && *(str - 3) == 94))
                {
                    goto LABEL_116;
                }
                lineWidth += text_DBCSCharWidth_639BC4;
                ++str;
                --maxLen;
            }
        }
    }
    if (lineWidth > maxWidth)
        return lineWidth;
    return maxWidth;
}

int __cdecl text_MeasureHeightFull_553EEA(struct text_font *font, unsigned char *str)
{
    return text_MeasureHeight_553F04(font, str, 100000);
}

int __cdecl text_MeasureHeight_553F04(struct text_font *font, unsigned char *str, int maxLen)
{
    int               height;
    int               lineHeight;
    struct text_font *curFont;
    int               fontIndex;
    char              ch;
    unsigned char     glyph;
    int               runningHeight;

    curFont = font;
    height = 0;
    runningHeight = 0;
    if (!maxLen)
        return 0;
    if (!str)
        return -105;
    if (font == (struct text_font *)-1)
        curFont = text_DefaultFontList_6CFC60;
    text_CurrentFont_6CF9E0 = curFont;
    if (!curFont)
    {
        while (1)
        {
            ch = (char)*str++;
            if (!ch)
                break;
            if (!maxLen--)
                break;
            if (ch == 10)
                height += 6;
        }
        height += 6;
        return height;
    }
    lineHeight = 0;
    while (1)
    {
        glyph = *str++;
        if (!glyph)
            break;
        if (!maxLen--)
            break;
        if (glyph == '^' && text_CaretIsGlyph_6CFC64)
        {
LABEL_76:
            lineHeight = text_CurrentFont_6CF9E0->lineHeight;
        }
        else if (glyph != '^' || *str)
        {
            if (glyph == '^' && *str == '^')
            {
                ++str;
                --maxLen;
                goto LABEL_76;
            }
            if (glyph == '^' && *str == 'f')
            {
                if (str[1] && str[2])
                {
                    /* ^fNN digits are sign-extended bytes (movsx at 0x55409E) */
                    fontIndex = 10 * ((signed char)str[1] - 48) + (signed char)str[2] - 48;
                    str += 3;
                    maxLen -= 3;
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
                }
                else
                {
                    maxLen = 0;
                }
            }
            else if (glyph == '^' && *str == 'c')
            {
                if (str[1] && str[2] && str[3])
                {
                    str += 4;
                    maxLen -= 4;
                }
                else
                {
                    maxLen = 0;
                }
            }
            else if (glyph == '^' && *str == 'r')
            {
                if (str[1] && str[2] && str[3] && str[4] && str[5] && str[6] && str[7] && str[8])
                {
                    str += 9;
                    maxLen -= 9;
                }
                else
                {
                    maxLen = 0;
                }
            }
            else if (glyph == '^' && *str == 'l')
            {
                ++str;
                --maxLen;
            }
            else if (glyph == 10)
            {
                /* a line without glyphs adds lineHeight + 1 to the running sum
                 * but does not update the returned height (original behaviour,
                 * kept) */
                if (lineHeight)
                {
                    runningHeight += lineHeight + 1;
                    height = runningHeight;
                    lineHeight = 0;
                }
                else
                {
                    runningHeight += text_CurrentFont_6CF9E0->lineHeight + 1;
                }
            }
            else if (glyph != '\r' && glyph != 0xFE)
            {
                if (text_DBCSFontData_6CFC5C
                    && *str
                    && text_IsLeadByte_556335(glyph, text_DBCSMode_639BC0)
                    && (*(str - 2) != 108 || *(str - 3) != 94))
                {
                    if (lineHeight < text_DBCSCharHeight_639BC8)
                        lineHeight = text_DBCSCharHeight_639BC8;
                    ++str;
                    --maxLen;
                }
                else if (lineHeight < text_CurrentFont_6CF9E0->lineHeight)
                {
                    goto LABEL_76;
                }
            }
        }
    }
    if (lineHeight)
        return runningHeight + lineHeight + 1;
    return height;
}
