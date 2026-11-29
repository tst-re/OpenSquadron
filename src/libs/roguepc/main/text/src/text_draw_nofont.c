/**
 * @file text_draw_nofont.c
 * @brief TEXT module -- built-in fixed-font glyph + line renderer
 *        (the font-resource-free "NoFont" path).
 *
 * text_FontData_639C08 is a byte blob whose leading dword table (read as
 * ((int *)blob)[ch + 1]) gives each glyph's byte offset, where { width,
 * height, 2 unused bytes, then a continuous MSB-first 1-bpp bitstream }
 * follows. The line renderer keeps the binary's goto/label control flow.
 *
 * Original source file: F:\btm\INSANE\source\TEXT\Text.c
 */

#include <stdint.h>

#include "insane/bitmap.h"  /* struct insane_bitmap, struct rect_xywh */
#include "text/nofont.h"

int text_TabWidth_639C04 = 20;      /* 0x639C04 = 0x14 */
int text_CaretIsGlyph_6CFC64;       /* 0x6CFC64, default 0 */

unsigned char __cdecl text_DrawCharNoFont_555C00(unsigned char *pixels, int x, int y,
                                                 char fgColor, char bgColor, int stride,
                                                 unsigned char charCode)
{
    unsigned int   row;
    unsigned char  bitMask;
    unsigned char  bits;
    unsigned int   col;
    int            rowOffset;
    unsigned char  height;
    int            glyphOffset;
    unsigned char *bitPtr;
    unsigned char *dst;
    unsigned char  width;

    glyphOffset = *(int *)&text_FontData_639C08[4 * charCode + 4];
    if (!glyphOffset)
        return 0;
    width = text_FontData_639C08[glyphOffset];
    height = text_FontData_639C08[glyphOffset + 1];
    bitMask = 0x80;
    bits = text_FontData_639C08[glyphOffset + 4];
    bitPtr = &text_FontData_639C08[glyphOffset + 5];
    rowOffset = stride * y;
    for (row = 0; row < height; ++row)
    {
        dst = &pixels[rowOffset + x];
        rowOffset += stride;
        for (col = 0; col < width; ++col)
        {
            if ((bitMask & bits) != 0)
                *dst = (unsigned char)fgColor;
            else
                *dst = (unsigned char)bgColor;
            ++dst;
            bitMask >>= 1;
            if (!bitMask)
            {
                bits = *bitPtr++;
                bitMask = 0x80;
            }
        }
    }
    return width;
}

void __cdecl text_DrawLineNoFont_55587D(struct insane_bitmap *dstBitmap, struct rect_xywh *clipRect,
                                        int x, int y, int *currentColor, int bgColor,
                                        unsigned char *str, int maxLen)
{
    int              prevMaxLen;
    int              startX;
    struct rect_xywh defaultClip;
    unsigned char    ch;

    startX = x;
    if (!clipRect)
    {
        defaultClip.x = 0;
        defaultClip.y = 0;
        defaultClip.width = dstBitmap->width;
        defaultClip.height = dstBitmap->height;
        clipRect = &defaultClip;
    }
    if (y + 5 < clipRect->height + clipRect->y)
    {
        /* left-clip skip does not check NUL or maxLen (original behaviour, kept) */
        while (x < clipRect->x)
        {
            ++str;
            --maxLen;
            x += 4;
        }
        while (1)
        {
            while (1)
            {
                ch = *str++;
                if (!ch)
                    return;
                prevMaxLen = maxLen--;
                if (prevMaxLen <= 0)
                    return;
                if (ch != 94 || !text_CaretIsGlyph_6CFC64)
                    break;
LABEL_55:
                if (x + 4 > clipRect->width + clipRect->x || ch > 0x7Eu)
                    return;
                x += text_DrawCharNoFont_555C00((unsigned char *)dstBitmap->pixels, x, y,
                                                (char)*currentColor, (char)bgColor,
                                                dstBitmap->width, ch);
            }
            if (ch != 94 || *str)
            {
                if (ch == 94 && *str == 94)
                {
                    ++str;
                    --maxLen;
                    goto LABEL_55;
                }
                if (ch == 94 && *str == 102)
                {
                    maxLen -= 3;
                    if (str[1])
                    {
                        if (str[2])
                            str += 3;
                        else
                            str += 2;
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
                                str += 4;
                            else
                                str += 3;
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
                                                    str += 9;
                                                else
                                                    str += 8;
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
                else if (ch == 9)
                {
                    x += text_TabWidth_639C04 - (x - startX) % text_TabWidth_639C04;
                }
                else if (ch != 13 && ch != 254)
                {
                    goto LABEL_55;
                }
            }
        }
    }
}
