/**
 * @file text_font.c
 * @brief TEXT module proportional-font path -- font lifecycle + the
 *        single-glyph draw. Glyph metrics + rendering go through the ANIMRES
 *        service (pageres, or the swe_link copy of it).
 *
 * Original source file: F:\btm\INSANE\source\TEXT\Text.c
 */

#include <stdint.h>

#include "text/font.h"
#include "text/nofont.h"

/* ------------------------------------------------------------------ */
/*  String-literal constants (Text.c .rdata).                          */
/* ------------------------------------------------------------------ */

static const char TEXT_C_63A328[]             = "F:\\btm\\INSANE\\source\\TEXT\\Text.c";
static const char TEXT_C_63A364[]             = "F:\\btm\\INSANE\\source\\TEXT\\Text.c";
static const char TEXT_C_63A388[]             = "F:\\btm\\INSANE\\source\\TEXT\\Text.c";
static const char CANNOT_OPEN_FONT_S_63A34C[] = "Cannot open font %s.";

/* ------------------------------------------------------------------ */
/*  Module globals.                                                    */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable *text_MemoryService_6CF9D8;
struct insane_animres_vtable *text_AnimResService_6CF9DC;
struct text_font             *text_CurrentFont_6CF9E0;
struct lec_share             *text_Share_6CF9E4;
struct text_font             *text_DefaultFontList_6CFC60;

void *text_DBCSFontData_6CFC5C;
int   text_DBCSMode_639BC0 = -1;
int   text_DBCSCharWidth_639BC4 = 16;   /* .data initial value 16 */
int   text_DBCSCharHeight_639BC8 = 16;  /* .data initial value 16 */

/* ------------------------------------------------------------------ */
/*  Low-byte (al / LOBYTE) helper for the DrawChar return value.       */
/* ------------------------------------------------------------------ */

#define SET_LOBYTE(v, b) ((v) = ((v) & ~0xFF) | ((int)(b) & 0xFF))

/* ------------------------------------------------------------------ */
/*  Font lifecycle.                                                    */
/* ------------------------------------------------------------------ */

int __cdecl text_LoadFont_553682(struct text_font **outFont, char *fontPath, int fontIndex)
{
    int status;

    *outFont = (struct text_font *)text_MemoryService_6CF9D8->Alloc_55032D(24, TEXT_C_63A328, 336);
    status = (*outFont != 0) - 1;
    if (*outFont == 0)
        return status;
    status = text_AnimResService_6CF9DC->Open(&(*outFont)->animHandle, fontPath);
    if (status)
    {
        text_Share_6CF9E4->Printf_50C66C(CANNOT_OPEN_FONT_S_63A34C, fontPath);
        if (*outFont)
            text_MemoryService_6CF9D8->Free_550477(*outFont, TEXT_C_63A364, 362);
        *outFont = 0;
        return status;
    }
    (*outFont)->node.prev = &(*outFont)->node;
    (*outFont)->node.next = &(*outFont)->node;
    (*outFont)->totalFrames = text_AnimResService_6CF9DC->GetTotalFrames((*outFont)->animHandle);
    if ((*outFont)->totalFrames <= 121)
    {
        if ((*outFont)->totalFrames <= 72)
        {
            if ((*outFont)->totalFrames <= 32)
                (*outFont)->lineHeight = 4;
            else
                (*outFont)->lineHeight = text_AnimResService_6CF9DC->GetFrameHeight((*outFont)->animHandle, 32);
        }
        else
        {
            (*outFont)->lineHeight = text_AnimResService_6CF9DC->GetFrameHeight((*outFont)->animHandle, 72);
        }
    }
    else
    {
        (*outFont)->lineHeight = text_AnimResService_6CF9DC->GetFrameHeight((*outFont)->animHandle, 121);
    }
    (*outFont)->fontIndex = fontIndex;
    return 0;
}

void __cdecl text_FreeFont_553803(struct text_font **fontPtr)
{
    if (*fontPtr)
    {
        if ((*fontPtr)->animHandle)
            text_AnimResService_6CF9DC->Close(&(*fontPtr)->animHandle);
        if (*fontPtr)
            text_MemoryService_6CF9D8->Free_550477(*fontPtr, TEXT_C_63A388, 380);
        *fontPtr = 0;
    }
}

/* ------------------------------------------------------------------ */
/*  Single-glyph draw.                                                 */
/* ------------------------------------------------------------------ */

char __cdecl text_DrawChar_554FFD(struct text_font *font, struct insane_bitmap *dstBitmap,
                                  struct rect_xywh *clipRect, int x, int y, int color,
                                  int blitMode, char flags, char charCode)
{
    int               status = 0;
    int               width;
    struct rect_xywh  defaultClip;
    struct text_font *curFont;

    curFont = font;
    if (font == (struct text_font *)-1)
        curFont = text_DefaultFontList_6CFC60;
    text_CaretIsGlyph_6CFC64 = flags & 0x80;
    if (!clipRect)
    {
        defaultClip.y = 0;
        defaultClip.x = 0;
        defaultClip.width = dstBitmap->width;
        defaultClip.height = dstBitmap->height;
        clipRect = &defaultClip;
    }
    SET_LOBYTE(status, (intptr_t)curFont);
    text_CurrentFont_6CF9E0 = curFont;
    if (curFont)
    {
        /* signed compare: codes >= 0x80 pass as negative frame indices
         * (original behaviour, kept) */
        if (curFont->totalFrames > charCode)
        {
            width = text_AnimResService_6CF9DC->GetFrameWidth(text_CurrentFont_6CF9E0->animHandle, charCode);
            if ((flags & 1) != 0)
                x -= width / 2;
            if ((flags & 2) != 0)
                x -= width;
            if ((flags & 0x10) != 0)
                /* EBX is never read: the usercall pass-through is dropped. */
                bitmap_FillRect_530830(dstBitmap, clipRect, x, y, width,
                                       text_CurrentFont_6CF9E0->lineHeight, blitMode);
            SET_LOBYTE(status, text_AnimResService_6CF9DC->Render(
                                   text_CurrentFont_6CF9E0->animHandle,
                                   dstBitmap,
                                   clipRect,
                                   x,
                                   y,
                                   (unsigned int)color,
                                   blitMode,
                                   charCode,
                                   2,
                                   0));   /* no source byte for a lone glyph */
        }
    }
    else
    {
        if ((flags & 1) != 0)
            x -= 2;
        if ((flags & 2) != 0)
            x -= 4;
        SET_LOBYTE(status, x);
        if (x >= clipRect->x)
        {
            status = clipRect->width + clipRect->x;
            if (x + 4 <= status)
            {
                SET_LOBYTE(status, (intptr_t)clipRect);
                if (y >= clipRect->y)
                {
                    SET_LOBYTE(status, (intptr_t)clipRect);
                    if (y + 5 <= clipRect->height + clipRect->y)
                        SET_LOBYTE(status, text_DrawCharNoFont_555C00((unsigned char *)dstBitmap->pixels,
                                                                      x, y, (char)color, (char)blitMode,
                                                                      dstBitmap->width,
                                                                      (unsigned char)charCode));
                }
            }
        }
    }
    text_CaretIsGlyph_6CFC64 = 0;
    return (char)status;
}
