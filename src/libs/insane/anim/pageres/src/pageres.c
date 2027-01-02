/**
 * @file pageres.c
 * @brief PAGERES -- the ANIMRES service. Faithful 1:1 port of Pageres.c.
 *
 * Decodes a paletted multi-frame sprite sheet and slices it into per-frame
 * rectangles (glyphs) by scanning for a background-colour grid. This is the
 * resource layer behind proportional font glyph rendering.
 *
 * The original Open, OpenPres, Startup, Render, ParseFrame and GetPixel take
 * EBX (ParseFrame and GetPixel also ECX) as a register pass-through to the
 * bitmap kernels, which use BL/BH as scratch only. The port has the cdecl
 * stack signatures and passes 0 for the kernels' EBX slot: EBX is never read.
 *
 * Original source file: Pageres.c (F:\btm\INSANE\source\ANIMATE\Pageres.c)
 */

#include <stdlib.h>   /* _byteswap_ulong */
#include <string.h>   /* memcpy, strcmp */

#include "pageres/pageres.h"
#include "pageres/rle.h"

/* ------------------------------------------------------------------ */
/*  String-literal constants (Pageres.c .rdata).                       */
/* ------------------------------------------------------------------ */

/* Service names used at Init/Shutdown. RegisterService takes char*. */
static char LECMODULE_INSANE_PAGERES_6327A0[] = "LECMODULE=insane_pageres";
static char ANIMRES_INSANGE_PAGE_6327BC[]     = "ANIMRES=insane_page";
static char ANIMRES_INSANGE_PAGE_6327D0[]     = "ANIMRES=insane_page";      /* writable: UnregisterService strips in place */
static char LECMODULE_INSANE_PAGERES_6327E4[] = "LECMODULE=insane_pageres"; /* writable: UnregisterService strips in place */

/* Service names used at Startup. */
static const char READANIM_IMAGES_632800[]  = "READANIM.images";
static const char BITMAP_STORAGE_632810[]    = "BITMAP.storage";
static const char MEMORY_WORKSPACE_632820[]  = "MEMORY.workspace";

/* Startup failure messages. */
static const char PAGERES_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_632834[]   = "PageRes Module: Cannot allocate bitmap services.";
static const char PAGERES_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_632868[]   = "PageRes Module: Cannot allocate memory services.";
static const char PAGERES_MODULE_CANNOT_ALLOCATE_READANIM_SERVICES_63289C[] = "PageRes Module: Cannot allocate readanim services.";

/* The magic compared by pageres_Open. PRES_62DF68 (the built-in sheet,
   pageres_fontdata.c) starts with these 4 bytes and a NUL, so strcmp routes
   it to pageres_OpenPres. */
static const char PRES_6328D0[] = "PRes";

/* Allocation tracking file tag (same string, three .rdata copies). */
static const char PAGERS_C_6328D8[] = "F:\\btm\\INSANE\\source\\ANIMATE\\Pageres.c";
static const char PAGERS_C_632900[] = "F:\\btm\\INSANE\\source\\ANIMATE\\Pageres.c";
static const char PAGERS_C_632928[] = "F:\\btm\\INSANE\\source\\ANIMATE\\Pageres.c";

/* ------------------------------------------------------------------ */
/*  Module globals.                                                    */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable  *pageres_MemoryService_6B0F60;
unsigned int                   pageres_ScanY_6B0F64;
unsigned int                   pageres_BgColor_6B0F68;
struct insane_bitmap_vtable   *pageres_BitmapService_6B0F6C;
struct lec_share              *pageres_Share_6B0F70;
struct insane_readanim_vtable *pageres_ReadAnimService_6B0F74;
unsigned int                   pageres_ScanX_6B0F78;
void                          *pageres_Config_6B0F7C;
struct pageres_handle         *pageres_Handle_6B0F80;

/* ------------------------------------------------------------------ */
/*  Vtables.                                                           */
/* ------------------------------------------------------------------ */

struct lec_module_vtable pageres_ModuleVtable_632770 =
{
    &pageres_InitPageresModule_50AB10,
    &pageres_Shutdown_50AB51,
    &pageres_Startup_50AB77,
    &pageres_Cleanup_50AC3F,
};

struct insane_animres_vtable pageres_AnimResVtable_632780 =
{
    &pageres_Open_50AC88,
    &pageres_Close_50B105,
    &pageres_Render_50B15E,
    &pageres_GetFrameCount_50B355,
    &pageres_GetCurrentFrame_50B374,
    &pageres_GetFrameWidth_50B393,
    &pageres_GetFrameHeight_50B3C3,
    &pageres_GetTotalFrames_50B333,
};

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl pageres_InitPageresModule_50AB10(struct lec_share *share, void *param)
{
    pageres_Share_6B0F70 = share;
    pageres_Config_6B0F7C = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_PAGERES_6327A0, &pageres_ModuleVtable_632770);
    pageres_Share_6B0F70->RegisterService_50BB16(ANIMRES_INSANGE_PAGE_6327BC, &pageres_AnimResVtable_632780);
    return 0;
}

int __cdecl pageres_Shutdown_50AB51(void)
{
    pageres_Share_6B0F70->UnregisterService_50BBDE(ANIMRES_INSANGE_PAGE_6327D0);
    return pageres_Share_6B0F70->UnregisterService_50BBDE(LECMODULE_INSANE_PAGERES_6327E4);
}

int __cdecl pageres_Startup_50AB77(void)
{
    pageres_ReadAnimService_6B0F74 =
        (struct insane_readanim_vtable *)pageres_Share_6B0F70->GetService_50BC78(READANIM_IMAGES_632800, pageres_Config_6B0F7C);
    pageres_BitmapService_6B0F6C =
        (struct insane_bitmap_vtable *)pageres_Share_6B0F70->GetService_50BC78(BITMAP_STORAGE_632810, pageres_Config_6B0F7C);
    pageres_MemoryService_6B0F60 =
        (struct memory_buffers_vtable *)pageres_Share_6B0F70->GetService_50BC78(MEMORY_WORKSPACE_632820, pageres_Config_6B0F7C);
    if (pageres_BitmapService_6B0F6C)
    {
        if (pageres_MemoryService_6B0F60)
        {
            if (pageres_ReadAnimService_6B0F74)
            {
                return pageres_Open_50AC88((void **)&pageres_Handle_6B0F80, (char *)PRES_62DF68);
            }
            else
            {
                pageres_Share_6B0F70->Printf_50C66C(PAGERES_MODULE_CANNOT_ALLOCATE_READANIM_SERVICES_63289C);
                return -1;
            }
        }
        else
        {
            pageres_Share_6B0F70->Printf_50C66C(PAGERES_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_632868);
            return -1;
        }
    }
    else
    {
        pageres_Share_6B0F70->Printf_50C66C(PAGERES_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_632834);
        return -1;
    }
}

void __cdecl pageres_Cleanup_50AC3F(void)
{
    pageres_Share_6B0F70->ReleaseService_50BDBD(pageres_ReadAnimService_6B0F74);
    pageres_Share_6B0F70->ReleaseService_50BDBD(pageres_MemoryService_6B0F60);
    pageres_Share_6B0F70->ReleaseService_50BDBD(pageres_BitmapService_6B0F6C);
    pageres_Close_50B105((void **)&pageres_Handle_6B0F80);
}

/* ------------------------------------------------------------------ */
/*  Open / decode.                                                     */
/* ------------------------------------------------------------------ */

int __cdecl pageres_Open_50AC88(void **outHandle, char *filename)
{
    struct hal_color_rgba palette[256];
    void *animHandle;
    int status;
    struct insane_bitmap *sheet;
    struct pageres_handle *page;
    int i;
    int height;
    int width;
    int frameIndex;
    enum bitmap_pixel_format pixelFormat;

    if (!strcmp(filename, PRES_6328D0))
        return pageres_OpenPres_50AF0F((struct pageres_handle **)outHandle, (struct pres_header *)filename);
    status = pageres_ReadAnimService_6B0F74->Open(&animHandle, filename);
    if (status)
        return status;
    pageres_ReadAnimService_6B0F74->GetFrameInfo(animHandle, &width, &height, 0, (int *)&pixelFormat, 0);
    status = pageres_BitmapService_6B0F6C->Create_50D2C7(&sheet, width, height, pixelFormat);
    if (status)
    {
LABEL_25:
        pageres_ReadAnimService_6B0F74->Close(&animHandle);
        return status;
    }
    status = pageres_ReadAnimService_6B0F74->GetFrame(animHandle, sheet, palette);
    if (status)
    {
        /* Guard: the original looks for frames in the sheet that was never filled. */
        pageres_BitmapService_6B0F6C->Free_50DAE8(&sheet);
        goto LABEL_25;
    }
    for (frameIndex = 0; !pageres_ParseFrame_50B3F3(sheet, frameIndex, 0); ++frameIndex)
        ;
    page = (struct pageres_handle *)pageres_MemoryService_6B0F60->Alloc_55032D(16 * frameIndex + 2072, PAGERS_C_6328D8, 221);
    status = (page != 0) - 1;
    if (page == 0)
    {
        pageres_BitmapService_6B0F6C->Free_50DAE8(&sheet);
        goto LABEL_25;
    }
    memcpy(page->palette, palette, 0x400u);
    memcpy(page->palette2, palette, 0x400u);
    for (i = 0; i < 256; ++i)
        page->palette[i].a = (unsigned char)i;   /* alpha of entry i = i: the masked blit reads the index back from it */
    for (i = 0; i < 256 && page->palette2[i].a >= 0xFEu; ++i)
        ;
    if (i >= 256)
    {
        /* palette2 alpha becomes 0xFF (0 for entry 255) only when every source alpha is >= 0xFE */
        for (i = 0; i < 256; ++i)
            page->palette2[i].a = (unsigned char)(-(i != 255));
    }
    page->bitmap = sheet;
    page->frameCount = frameIndex;
    for (i = 0; i < frameIndex; ++i)
        pageres_ParseFrame_50B3F3(sheet, i, &page->frameEntries[i]);
    pageres_ReadAnimService_6B0F74->Close(&animHandle);
    *outHandle = page;
    return 0;
}

int __cdecl pageres_OpenPres_50AF0F(struct pageres_handle **outHandle, struct pres_header *presData)
{
    int unpackedSize;
    int status;
    struct insane_bitmap *sheet;
    struct pageres_handle *page;
    int i;
    int height;
    unsigned int packedSize;
    int width;
    int frameIndex;

    width = ((presData->width >> 8) & 0xFF) | ((presData->width & 0xFF) << 8);
    height = ((presData->height >> 8) & 0xFF) | ((presData->height & 0xFF) << 8);
    packedSize = _byteswap_ulong(presData->packedSize);   /* read but not used (original behaviour, kept) */
    (void)packedSize;
    unpackedSize = (int)_byteswap_ulong(presData->unpackedSize);
    status = pageres_BitmapService_6B0F6C->Create_50D2C7(&sheet, width, height, 0);
    if (status)
        return status;
    rle_DecodeBytes_550B80((unsigned char *)sheet->pixels, presData->pixelData, unpackedSize);
    for (frameIndex = 0; !pageres_ParseFrame_50B3F3(sheet, frameIndex, 0); ++frameIndex)
        ;
    page = (struct pageres_handle *)pageres_MemoryService_6B0F60->Alloc_55032D(16 * frameIndex + 2072, PAGERS_C_632900, 292);
    status = (page != 0) - 1;
    if (page == 0)
    {
        pageres_BitmapService_6B0F6C->Free_50DAE8(&sheet);
        return status;
    }
    /* only palette is filled; palette2 stays uninitialised (original behaviour, kept) */
    memcpy(page->palette, presData->palette, 0x400u);
    for (i = 0; i < 256; ++i)
        page->palette[i].a = (unsigned char)i;
    page->bitmap = sheet;
    page->frameCount = frameIndex;
    for (i = 0; i < frameIndex; ++i)
        pageres_ParseFrame_50B3F3(sheet, i, &page->frameEntries[i]);
    *outHandle = page;
    return 0;
}

void __cdecl pageres_Close_50B105(void **handlePtr)
{
    struct pageres_handle **pagePtr = (struct pageres_handle **)handlePtr;

    /* (*pagePtr)->bitmap is read before *pagePtr is checked for NULL -- original behaviour, kept */
    if ((*pagePtr)->bitmap)
        pageres_BitmapService_6B0F6C->Free_50DAE8(&(*pagePtr)->bitmap);
    if (*pagePtr)
        pageres_MemoryService_6B0F60->Free_550477(*pagePtr, PAGERS_C_632928, 329);
    *pagePtr = 0;
}

/* ------------------------------------------------------------------ */
/*  Render.                                                             */
/* ------------------------------------------------------------------ */

int __cdecl pageres_Render_50B15E(void *handle, struct insane_bitmap *dstBitmap,
                                  struct rect_xywh *clipRect, int dstX, int dstY,
                                  unsigned int colorKey, int bgColor, int frameIndex,
                                  int blitMode, char *srcCharPtr)
{
    unsigned short compositeAlpha;
    unsigned short maskAlpha;
    struct pageres_handle *page;
    struct rect_xywh dstRect;

    (void)bgColor;
    (void)srcCharPtr;

    page = (struct pageres_handle *)handle;
    if (!handle)
        page = pageres_Handle_6B0F80;
    if (!page)
        return -1;
    if (frameIndex < 0 || frameIndex >= page->frameCount)
        return -105;
    dstRect = page->frameEntries[frameIndex];
    dstRect.x = dstX;   /* dstRect = frame size placed at (dstX, dstY), then clipped */
    dstRect.y = dstY;
    if (clipRect)
        rect_IntersectRect_5507E3(&dstRect, &dstRect, clipRect);
    if ((blitMode & 2) != 0)
    {
        if (dstBitmap->colorModel)
            maskAlpha = (unsigned short)((colorKey >> 24) & 0xFF);
        else
            maskAlpha = 255;
        /* source origin = destination minus the frame position in the sheet; EBX is never read (0) */
        bitmap_BlitMasked_533420(dstBitmap,
            &dstRect,
            dstX - page->frameEntries[frameIndex].x,
            dstY - page->frameEntries[frameIndex].y,
            page->bitmap,
            page->palette,
            maskAlpha,
            colorKey);
    }
    else if ((blitMode & 1) != 0)
    {
        bitmap_BlitUp_52EA80(dstBitmap,
            &dstRect,
            dstX - page->frameEntries[frameIndex].x,
            dstY - page->frameEntries[frameIndex].y,
            page->bitmap,
            (unsigned short *)page->palette);
    }
    else
    {
        if (dstBitmap->colorModel)
            compositeAlpha = (unsigned short)((colorKey >> 24) & 0xFF);
        else
            compositeAlpha = 255;
        bitmap_Composite_52EE70(dstBitmap,
            &dstRect,
            dstX - page->frameEntries[frameIndex].x,
            dstY - page->frameEntries[frameIndex].y,
            page->bitmap,
            page->palette2,
            compositeAlpha);
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Frame-metric queries.                                              */
/* ------------------------------------------------------------------ */

int __cdecl pageres_GetTotalFrames_50B333(void *handle)
{
    struct pageres_handle *page = (struct pageres_handle *)handle;

    if (!page)
        page = pageres_Handle_6B0F80;
    if (page)
        return page->frameCount;
    else
        return 0;
}

int __cdecl pageres_GetFrameCount_50B355(void *handle)
{
    struct pageres_handle *page = (struct pageres_handle *)handle;

    if (!page)
        page = pageres_Handle_6B0F80;
    if (page)
        return 0;
    else
        return 0;
}

int __cdecl pageres_GetCurrentFrame_50B374(void *handle)
{
    struct pageres_handle *page = (struct pageres_handle *)handle;

    if (!page)
        page = pageres_Handle_6B0F80;
    if (page)
        return 0;
    else
        return 0;
}

int __cdecl pageres_GetFrameWidth_50B393(void *handle, int frameIndex)
{
    struct pageres_handle *page = (struct pageres_handle *)handle;

    if (!page)
        page = pageres_Handle_6B0F80;
    if (page)
        return page->frameEntries[frameIndex].width;
    else
        return 1;
}

int __cdecl pageres_GetFrameHeight_50B3C3(void *handle, int frameIndex)
{
    struct pageres_handle *page = (struct pageres_handle *)handle;

    if (!page)
        page = pageres_Handle_6B0F80;
    if (page)
        return page->frameEntries[frameIndex].height;
    else
        return 1;
}

/* ------------------------------------------------------------------ */
/*  Sprite-sheet frame scanner + pixel reader.                         */
/* ------------------------------------------------------------------ */

int __cdecl pageres_ParseFrame_50B3F3(struct insane_bitmap *sheet, int frameIndex,
                                      struct rect_xywh *outRect)
{
    int frameHeight;
    int frameWidth;

    if (frameIndex)
    {
        while (pageres_GetPixel_50B6A9(sheet, (int)pageres_ScanX_6B0F78, (int)pageres_ScanY_6B0F64) != pageres_BgColor_6B0F68
               && pageres_ScanX_6B0F78 < (unsigned int)sheet->width)
            ++pageres_ScanX_6B0F78;
        while (pageres_GetPixel_50B6A9(sheet, (int)pageres_ScanX_6B0F78, (int)pageres_ScanY_6B0F64) == pageres_BgColor_6B0F68
               && pageres_ScanX_6B0F78 < (unsigned int)sheet->width)
            ++pageres_ScanX_6B0F78;
        if (pageres_GetPixel_50B6A9(sheet, (int)pageres_ScanX_6B0F78, (int)(pageres_ScanY_6B0F64 - 1)) != pageres_BgColor_6B0F68)
        {
            /* next frame row: both loops below advance until the first background pixel in column 1 -- original behaviour, kept */
            pageres_ScanX_6B0F78 = 1;
            do
            {
                if (++pageres_ScanY_6B0F64 >= (unsigned int)sheet->height)
                    return -1;
            } while (pageres_GetPixel_50B6A9(sheet, (int)pageres_ScanX_6B0F78, (int)pageres_ScanY_6B0F64) != pageres_BgColor_6B0F68);
            do
            {
                if (++pageres_ScanY_6B0F64 >= (unsigned int)sheet->height)
                    return -1;
            } while (pageres_GetPixel_50B6A9(sheet, (int)pageres_ScanX_6B0F78, (int)pageres_ScanY_6B0F64) != pageres_BgColor_6B0F68);
            ++pageres_ScanY_6B0F64;
        }
    }
    else
    {
        pageres_ScanX_6B0F78 = 1;
        pageres_ScanY_6B0F64 = 1;
        pageres_BgColor_6B0F68 = pageres_GetPixel_50B6A9(sheet, 0, 0);
        while (pageres_GetPixel_50B6A9(sheet, (int)pageres_ScanX_6B0F78, (int)pageres_ScanY_6B0F64) == pageres_BgColor_6B0F68
               && pageres_ScanX_6B0F78 < (unsigned int)sheet->width)
            ++pageres_ScanX_6B0F78;
    }
    if (pageres_GetPixel_50B6A9(sheet, (int)pageres_ScanX_6B0F78, (int)pageres_ScanY_6B0F64) == pageres_BgColor_6B0F68)
        return -2;   /* no frame at the scan position */
    for (frameWidth = 1;
         pageres_GetPixel_50B6A9(sheet, frameWidth + (int)pageres_ScanX_6B0F78, (int)pageres_ScanY_6B0F64) != pageres_BgColor_6B0F68
         && pageres_ScanX_6B0F78 + (unsigned int)frameWidth < (unsigned int)sheet->width;
         ++frameWidth)
    {
        ;
    }
    for (frameHeight = 1;
         pageres_GetPixel_50B6A9(sheet, (int)pageres_ScanX_6B0F78, frameHeight + (int)pageres_ScanY_6B0F64) != pageres_BgColor_6B0F68
         && pageres_ScanY_6B0F64 + (unsigned int)frameHeight < (unsigned int)sheet->height;
         ++frameHeight)
    {
        ;
    }
    if (outRect)
    {
        outRect->x = (int)pageres_ScanX_6B0F78;
        outRect->y = (int)pageres_ScanY_6B0F64;
        outRect->width = frameWidth;
        outRect->height = frameHeight;
    }
    return 0;
}

unsigned int __cdecl pageres_GetPixel_50B6A9(struct insane_bitmap *bitmap, int x, int y)
{
    /* Guard: the converters for 16-bit RGB always do a pair of pixels after an odd one. The original has room for one
       pixel only, so they write past it, and read past the sheet at its end. */
    unsigned int converted[3] = {0};
    unsigned char source[8] = {0};
    const unsigned char *pixel;

    /* Guard: outside of the sheet is background (the line color in docs/formats/bm.md). The original reads the pixel
       that lies there in memory, so a sheet without lines between its frames could be scanned for ever. */
    if (x < 0 || y < 0 || x >= bitmap->width || y >= bitmap->height)
    {
        return pageres_BgColor_6B0F68;
    }

    pixel = (const unsigned char *)bitmap->pixels + y * bitmap->stride + x * bitmap->bytesPerPixel;

    if (!bitmap->colorModel)
    {
        return *pixel;
    }

    memcpy(source, pixel, (size_t)bitmap->bytesPerPixel);
    bitmap_ConvertToARGB32_52F874(source, bitmap, 1u, 0, converted);

    return converted[0];
}
