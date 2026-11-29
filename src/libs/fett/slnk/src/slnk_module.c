/**
 * @file slnk_module.c
 * @brief LINK module services: the LECMODULE lifecycle, the hooked ANIMRES
 *        copy (GetFrameWidth and Render hooks), the mouse hit test and the
 *        DEBUG service.
 *
 * The Render hook records the screen rectangles of the glyphs that fall in a
 * live link's text span (at most two, one per drawn line), draws the link
 * underline and renders the glyph in the link colour; the hit test walks
 * those rectangles.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\Link.c
 */

#include <stdint.h>
#include <string.h>  /* memcpy */

#include "slnk/links.h"
#include "insane/services.h"   /* insane_AnimRes_708664 */
#include "insane/bitmap.h"     /* bitmap_DrawHLine_531BEE, struct insane_bitmap */
#include "list/list.h"         /* list_Init_550A90 */


/* ------------------------------------------------------------------ */
/*  String literals (Link.c .data).                                    */
/* ------------------------------------------------------------------ */

/* Writable: lec_UnregisterService_50BBDE strips whitespace from the name in place. */
static char LECMODULE_SWE_LINK_60E8FC[]       = "LECMODULE=swe_link";
static char ANIMRES_EQ_SWE_LINK_TEXT_60E910[] = "ANIMRES=swe_link_text";
static char DEBUG_SWE_LINK_DEBUG_60E928[]     = "DEBUG=swe_link_debug";
static char DEBUG_SWE_LINK_DEBUG_60E940[]     = "DEBUG=swe_link_debug";
static char LECMODULE_SWE_LINK_60E958[]       = "LECMODULE=swe_link";
static char ANIMRES_EQ_SWE_LINK_TEXT_60E96C[] = "ANIMRES=swe_link_text";
static char LINK_MODULE_ANIMRES_SERVICES_ARE_LINKED_CIRCULARLY__60E984[] =
    "Link Module: AnimRes Services are linked circularly.";
static char LOCAL_LINKS_60EBA0[]              = "Local Links\n";
static char _LD_D_D_D_D_C_C_C_C_60EBB0[]      = "%ld. (%d,%d,%d,%d)   '%c%c%c%c...'\n";
static char TEXT_LINKS_60EBD4[]               = "Text Links";
static char SWEET_TEXT_HYPERLINK_SYSTEM_60EBE0[] = "SWEET text hyperlink System.";
static char THIS_IS_THE_DEBUGGING_INTERFACE_FOR_THE_SWEET_TEXT_HYPERLINK_MODULE_60EC00[] =
    "This is the debugging interface for the SWEET text-hyperlink module.";

/* ------------------------------------------------------------------ */
/*  Module globals.                                                    */
/* ------------------------------------------------------------------ */

struct lec_module_vtable slnk_ModuleVtable_60E8D8 = {
    &slnk_Init_4F1370,
    &slnk_Shutdown_4F13C6,
    &slnk_Startup_4F13FD,
    &slnk_Cleanup_4F1476,
};

struct insane_debug_vtable slnk_DebugVtable_60E8E8 = {
    &slnk_DebugQuery_4F265A,
    &slnk_dbg_SetFlags_4F2696,
    &slnk_dbg_GetFlags_4F26A3,
};

/* Render hook state. Both pen globals start at -1 in .data (60E8F4, 60E8F8). */
static int    slnk_PrevPenXEnd_60E8F4 = -1;   /* right edge of the previous link glyph */
static int    slnk_PrevPenY_60E8F8    = -1;   /* pen y of the previous link glyph, -1 = none */
static char  *slnk_PrevSrcChar_669A24;        /* source byte of the previous glyph */
static int    slnk_ScrollBias_669A28;         /* frame bias for fonts over 256 frames */

struct insane_animres_vtable slnk_AnimresVtable_6599B0;
struct lec_share            *slnk_Share_6599E0;
void                        *slnk_Config_6599F8;
static int                   slnk_DebugFlags_669A10;
static struct slnk_link_entry *slnk_LastHitEntry_669A20;   /* link of the previous hit */
static char                  slnk_str_Empty_669A2C[4];     /* "" (.bss) */

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                         */
/* ------------------------------------------------------------------ */

int __cdecl slnk_Init_4F1370(struct lec_share *share, void *param)
{
    slnk_Share_6599E0 = share;
    slnk_Config_6599F8 = param;
    share->RegisterService_50BB16(LECMODULE_SWE_LINK_60E8FC, &slnk_ModuleVtable_60E8D8);
    slnk_Share_6599E0->RegisterService_50BB16(ANIMRES_EQ_SWE_LINK_TEXT_60E910, &slnk_AnimresVtable_6599B0);
    slnk_Share_6599E0->RegisterService_50BB16(DEBUG_SWE_LINK_DEBUG_60E928, &slnk_DebugVtable_60E8E8);
    return 0;
}

int __cdecl slnk_Shutdown_4F13C6(void)
{
    slnk_Share_6599E0->UnregisterService_50BBDE(DEBUG_SWE_LINK_DEBUG_60E940);
    slnk_Share_6599E0->UnregisterService_50BBDE(LECMODULE_SWE_LINK_60E958);
    return slnk_Share_6599E0->UnregisterService_50BBDE(ANIMRES_EQ_SWE_LINK_TEXT_60E96C);
}

int __cdecl slnk_Startup_4F13FD(void)
{
    if (insane_AnimRes_708664 == &slnk_AnimresVtable_6599B0)
    {
        slnk_Share_6599E0->Printf_50C66C(LINK_MODULE_ANIMRES_SERVICES_ARE_LINKED_CIRCULARLY__60E984);
        return -1;
    }
    else
    {
        memcpy(&slnk_AnimresVtable_6599B0, insane_AnimRes_708664, sizeof(slnk_AnimresVtable_6599B0));
        slnk_AnimresVtable_6599B0.Render        = &slnk_AnimresRenderHook_4F2265;
        slnk_AnimresVtable_6599B0.GetFrameWidth = &slnk_AnimresGetFrameWidthHook_4F2225;
        list_Init_550A90(&slnk_TrackList1_6599E8);
        list_Init_550A90(&slnk_TrackList2_669A00);
        list_Init_550A90(&slnk_TrackList3_6599D0);
        return 0;
    }
}

void __cdecl slnk_Cleanup_4F1476(void)
{
    slnk_FreeAllLinks_4F1A14();
    slnk_ClearIndex_4F19AB();
}

/* ------------------------------------------------------------------ */
/*  Mouse hit test.                                                    */
/* ------------------------------------------------------------------ */

char *__cdecl slnk_HitTest_4F1FC1(int mouseX, int mouseY, int *outNodeInstance)
{
    int                     dumpHeight;
    int                     dumpWidth;
    int                     rectIdx;
    struct slnk_link_entry *dumpLink;
    struct slnk_link_entry *clearLink;
    struct slnk_link_entry *link;

    slnk_CurrentLinkId_669A18 = 0;
    slnk_CurrentLinkParam_669A1C = 0;
    if ((slnk_DebugFlags_669A10 & 0xC0000000) != 0)
    {
        /* DrawBox(0, 0, GetWidth(), GetHeight(), ' '): the arguments are
           evaluated right to left, GetHeight first. */
        dumpHeight = insane_VirtHerc_708618->GetHeight_5B8C13();
        dumpWidth = insane_VirtHerc_708618->GetWidth_5B8C20();
        insane_VirtHerc_708618->DrawBox_5B8BE8(0, 0, dumpWidth, dumpHeight, ' ');
        insane_VirtHerc_708618->SetCursor_5B89A6(0, 0);
        insane_VirtHerc_708618->Printf_5B8A7E(LOCAL_LINKS_60EBA0);
        for (dumpLink = (struct slnk_link_entry *)slnk_TrackList3_6599D0.last;
             dumpLink != (struct slnk_link_entry *)&slnk_TrackList3_6599D0;
             dumpLink = (struct slnk_link_entry *)dumpLink->node.prev)
        {
            insane_VirtHerc_708618->Printf_5B8A7E(
                _LD_D_D_D_D_C_C_C_C_60EBB0,
                dumpLink->uniqueId,
                dumpLink->rects[0].x,
                dumpLink->rects[0].y,
                dumpLink->rects[0].width,
                dumpLink->rects[0].height,
                (unsigned char)dumpLink->textStart[0],
                (unsigned char)dumpLink->textStart[1],
                (unsigned char)dumpLink->textStart[2],
                (unsigned char)dumpLink->textStart[3]);
        }
    }
    for (clearLink = (struct slnk_link_entry *)slnk_TrackList3_6599D0.last;
         clearLink != (struct slnk_link_entry *)&slnk_TrackList3_6599D0;
         clearLink = (struct slnk_link_entry *)clearLink->node.prev)
    {
        clearLink->flags &= ~1;   /* clear the hover bit of every link */
    }
    for (link = (struct slnk_link_entry *)slnk_TrackList3_6599D0.last;
         link != (struct slnk_link_entry *)&slnk_TrackList3_6599D0;
         link = (struct slnk_link_entry *)link->node.prev)
    {
        for (rectIdx = 0; rectIdx < link->rectCount; ++rectIdx)
        {
            if (mouseX >= link->rects[rectIdx].x
                && mouseY >= link->rects[rectIdx].y
                && mouseX < link->rects[rectIdx].width + link->rects[rectIdx].x
                && mouseY < link->rects[rectIdx].height + link->rects[rectIdx].y)
            {
                link->flags |= 1;   /* or al, 1 */
                slnk_CurrentLinkId_669A18 = link->uniqueId;
                slnk_CurrentLinkParam_669A1C = link != slnk_LastHitEntry_669A20;
                if (outNodeInstance)
                    *outNodeInstance = link->indexEntry->nodeInstance;
                slnk_LastHitEntry_669A20 = link;
                return link->indexEntry->keyText;
            }
        }
    }
    slnk_LastHitEntry_669A20 = 0;
    return 0;
}

/* ------------------------------------------------------------------ */
/*  ANIMRES hooks.                                                     */
/* ------------------------------------------------------------------ */

int __cdecl slnk_AnimresGetFrameWidthHook_4F2225(void *resource, int frameType)
{
    /* '[' and ']' here, while the render hook treats '{' and '}' as bank codes
       (original behaviour, kept). */
    if ((frameType == 91 || frameType == 93) && insane_AnimRes_708664->GetTotalFrames(resource) > 256)
        return 0;
    else
        return insane_AnimRes_708664->GetFrameWidth(resource, frameType);
}

int __cdecl slnk_AnimresRenderHook_4F2265(void *resource, struct insane_bitmap *bitmap,
                                          struct rect_xywh *clipRect, int penX, int penY,
                                          unsigned int colorKey, int unused, int frameIndex,
                                          int blitMode, char *srcCharPtr)
{
    struct hal_color_rgba   linkColor;
    struct slnk_link_entry *link;
    int                     glyphHeight;
    int                     glyphWidth;
    int                     totalFrames;
    int                     rowVisible;

    totalFrames = insane_AnimRes_708664->GetTotalFrames(resource);
    if (srcCharPtr < slnk_PrevSrcChar_669A24 || srcCharPtr > slnk_PrevSrcChar_669A24 + 100)
        slnk_ScrollBias_669A28 = 0;
    if (totalFrames > 256)
    {
        if (frameIndex == 123)
        {
            slnk_ScrollBias_669A28 += 256;
            /* '{' is consumed: the previous source pointer is srcCharPtr - 1
               (4F22C4 sub edx, 1). */
            slnk_PrevSrcChar_669A24 = srcCharPtr - 1;
            return 0;
        }
        if (frameIndex == 125)
        {
            slnk_ScrollBias_669A28 -= 256;
            if (slnk_ScrollBias_669A28 < 0)
                slnk_ScrollBias_669A28 = 0;
            slnk_PrevSrcChar_669A24 = srcCharPtr;
            return 0;
        }
        frameIndex += slnk_ScrollBias_669A28;
    }
    if (resource && frameIndex > 32)
    {
        glyphWidth = insane_AnimRes_708664->GetFrameWidth(resource, frameIndex);
        glyphHeight = insane_AnimRes_708664->GetFrameHeight(resource, 112);
        if (clipRect)
            rowVisible = glyphHeight + penY >= clipRect->y && penY <= clipRect->height + clipRect->y;
        else
            /* unsigned compare (4F2376 jbe): a negative penY counts as below
               the bitmap (original behaviour, kept). */
            rowVisible = glyphHeight + penY >= 0 && (unsigned int)penY <= (unsigned int)bitmap->height;
        if (rowVisible)
        {
            for (link = (struct slnk_link_entry *)slnk_TrackList3_6599D0.last;
                 link != (struct slnk_link_entry *)&slnk_TrackList3_6599D0;
                 link = (struct slnk_link_entry *)link->node.prev)
            {
                if (srcCharPtr >= link->textStart && srcCharPtr < link->textEnd)
                {
                    if (srcCharPtr == link->textStart
                        || slnk_PrevSrcChar_669A24 < link->textStart
                        || slnk_PrevSrcChar_669A24 > srcCharPtr)
                    {
                        link->rects[0].x = penX;
                        link->rects[0].y = penY;
                        link->rects[0].width = glyphWidth;
                        link->rects[0].height = glyphHeight;
                        link->rectCount = 1;
                    }
                    else if (link->rectCount)
                    {
                        if (link->rects[link->rectCount - 1].y == penY)
                        {
                            link->rects[link->rectCount - 1].width += glyphWidth;
                        }
                        else if (link->rectCount < 2)
                        {
                            link->rects[link->rectCount].x = penX;
                            link->rects[link->rectCount].y = penY;
                            link->rects[link->rectCount].width = glyphWidth;
                            link->rects[link->rectCount].height = glyphHeight;
                            ++link->rectCount;
                        }
                    }
                    if ((link->flags & 1) != 0)
                        linkColor = link->color2;
                    else
                        linkColor = link->color1;
                    /* 4F251A: the link colour overwrites the colorKey argument
                       slot; the underline and the Render call below use it. */
                    memcpy(&colorKey, &linkColor, sizeof(colorKey));
                    /* Continue the underline from the previous glyph end only on
                       the same row, within 50 px, and not for the first two span
                       bytes (textStart, textStart + 1; 4F2551 add eax, 1). */
                    if (slnk_PrevPenY_60E8F8 != penY
                        || penX <= slnk_PrevPenXEnd_60E8F4
                        || penX >= slnk_PrevPenXEnd_60E8F4 + 50
                        || srcCharPtr == link->textStart
                        || srcCharPtr == link->textStart + 1)
                    {
                        bitmap_DrawHLine_531BEE(bitmap, clipRect, penX, glyphHeight + penY,
                                                glyphWidth, (int)colorKey);
                    }
                    else
                    {
                        bitmap_DrawHLine_531BEE(bitmap, clipRect, slnk_PrevPenXEnd_60E8F4,
                                                glyphHeight + penY,
                                                penX + glyphWidth - slnk_PrevPenXEnd_60E8F4,
                                                (int)colorKey);
                    }
                    /* The original Render receives all 10 arguments (pageres
                       ignores srcCharPtr). */
                    insane_AnimRes_708664->Render(resource, bitmap, clipRect, penX, penY, colorKey,
                                                  unused, frameIndex, blitMode, srcCharPtr);
                    slnk_PrevSrcChar_669A24 = srcCharPtr;
                    slnk_PrevPenXEnd_60E8F4 = glyphWidth + penX;
                    slnk_PrevPenY_60E8F8 = penY;
                    return 0;
                }
            }
        }
    }
    if (frameIndex != 32)
        slnk_PrevPenY_60E8F8 = -1;
    insane_AnimRes_708664->Render(resource, bitmap, clipRect, penX, penY, colorKey,
                                  unused, frameIndex, blitMode, srcCharPtr);
    slnk_PrevSrcChar_669A24 = srcCharPtr;
    return 0;
}

/* ------------------------------------------------------------------ */
/*  DEBUG service.                                                     */
/* ------------------------------------------------------------------ */

char *__cdecl slnk_DebugQuery_4F265A(int cmd)
{
    switch (cmd)
    {
        case 0:
            return TEXT_LINKS_60EBD4;
        case 1:
            return SWEET_TEXT_HYPERLINK_SYSTEM_60EBE0;
        case 2:
            return THIS_IS_THE_DEBUGGING_INTERFACE_FOR_THE_SWEET_TEXT_HYPERLINK_MODULE_60EC00;
    }
    return slnk_str_Empty_669A2C;
}

int __cdecl slnk_dbg_SetFlags_4F2696(int flags)
{
    slnk_DebugFlags_669A10 = flags;
    return flags;
}

int __cdecl slnk_dbg_GetFlags_4F26A3(void)
{
    return slnk_DebugFlags_669A10;
}
