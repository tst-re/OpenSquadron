/**
 * @file sgfx.c
 * @brief SGFX -- the GRAPHIC SCROBJECT type driver: module init and the 19-slot
 *        vtable, the decoded-image cache, the image loader (LoadImage) and the
 *        per-frame content path (Refresh / Interpolate / Render), and the
 *        second half (Save / Load, the editor slots -- property forms and
 *        mirror / rotate, stubs in the playable build -- crop drag and
 *        Set / GetProperty).
 *
 * Original source file: O_Graph.c
 */

#include <stddef.h>  /* offsetof */
#include <stdint.h>  /* intptr_t */
#include <stdio.h>   /* sprintf */
#include <string.h>  /* memset, strcpy, memcpy, strlen, _stricmp */

#include "sgfx/sgfx.h"
#include "lecshare/log.h"     /* lec_LogMessage_550950 */
#include "insane/stdfile.h"   /* insane_File_708644 */
#include "str/str.h"      /* str_SkipTokens / str_TrimString */
#include "dirtyrect/dirtyrect.h"    /* dirtyrect_AddRectMerge_50309C */
#include "swe/sobj.h"         /* sobj_DrawBackground / sobj_DrawFrame */
#include "gui/gui.h"          /* struct gui_file_filter, struct gui_form_def */

#include "random/random.h"    /* random_Range_550A30 (animation random-frame pick) */

/* Byte extraction (mirror the decompiler HIBYTE / BYTE1 / BYTE2). */
#define SGFX_HIBYTE(x) (((unsigned int)(x) >> 24) & 0xFF)
#define SGFX_BYTE1(x)  (((unsigned int)(x) >> 8) & 0xFF)
#define SGFX_BYTE2(x)  (((unsigned int)(x) >> 16) & 0xFF)

/* The Properties form's userCallback (defined below, referenced by EditProperties). */

_Static_assert(sizeof(struct sgfx_instance) == 2932, "sgfx_instance must be 2932 bytes");
_Static_assert(sizeof(struct sgfx_cache_entry) == 1048, "sgfx_cache_entry must be 1048 bytes");

/* Offsets of the members that were renamed or retyped (palette, crop, image
   settings, drawn flag, frame pointers). */
_Static_assert(offsetof(struct sgfx_instance, cropWidth) == 0x1F0, "cropWidth");
_Static_assert(offsetof(struct sgfx_instance, cropHeight) == 0x1F4, "cropHeight");
_Static_assert(offsetof(struct sgfx_instance, palette) == 0x308, "palette");
_Static_assert(offsetof(struct sgfx_instance, flippedPalette) == 0x708, "flippedPalette");
_Static_assert(sizeof(((struct sgfx_instance *)0)->palette) == 1024, "palette size");
_Static_assert(offsetof(struct sgfx_instance, brightness) == 0xB28, "brightness");
_Static_assert(offsetof(struct sgfx_instance, contrast) == 0xB2C, "contrast");
_Static_assert(offsetof(struct sgfx_instance, transparentColor) == 0xB30, "transparentColor");
_Static_assert(offsetof(struct sgfx_instance, drawn) == 0xB58, "drawn");
_Static_assert(offsetof(struct sgfx_cache_entry, palette) == 0x14, "cache palette");
_Static_assert(offsetof(struct sgfx_cache_entry, framePtrs) == 0x414, "framePtrs");

/* ------------------------------------------------------------------ */
/*  String-literal constants (O_Graph.c .rdata).                       */
/* ------------------------------------------------------------------ */

static char       LECMODULE_SWE_GRAPHIC_619140[] = "LECMODULE=swe_graphic";
static char       SCROBJECT_GRAPHIC_619158[]     = "SCROBJECT=graphic";
static char       SCROBJECT_GRAPHIC_61916C[]     = "SCROBJECT=graphic";    /* writable: UnregisterService strips in place */
static char       LECMODULE_SWE_GRAPHIC_619180[] = "LECMODULE=swe_graphic"; /* writable: UnregisterService strips in place */

static char GRAPHIC_6191A4[] = "Graphic";
static char GRAPHIC_SCREEN_OBJECT_SHORT_DESCRIPTION_6191AC[] = "Graphic Screen Object (Short description)";
static char GRAPHIC_SCREEN_OBJECT_LONG_DESCRIPTION_6191D8[]  = "Graphic Screen Object (Long description)";
static char GRPH_619204[]    = "GRPH";
static char GRAPHIC_61920C[] = "Graphic";
static char aG_61920A[]      = "g";

static const char O_GRAPH_C_619214[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";
static const char O_GRAPH_C_61923C[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";
static const char O_GRAPH_C_619284[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";
static const char O_GRAPH_C_6192CC[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";

/* sgfx_Startup filter-list format strings. The short .rdata strings render
   empty in the data export; S_619198 builds one wildcard filter entry per
   reported extension (the trailing entry is ANY_EXTENSION "*.*"). */
static const char S_619198[]            = "*%s";
static const char ANY_EXTENSION_61919C[] = "*.*";

static char sgfx_EmptyString_6A5F74[4] = "";

/* ------------------------------------------------------------------ */
/*  Module globals (O_Graph.c .data / .bss).                           */
/* ------------------------------------------------------------------ */

struct lec_share *sgfx_Share_6729C8;
void             *sgfx_Param_6A5E4C;

/* Supported-image file-mask list (built by Startup; the original passes it to
   the editor's import file dialog, a stub here): one gui_file_filter object
   with default index, count and list. sgfx_ExtensionNames holds the mask
   strings the list points into. The initial single entry points at the
   placeholder 4 bytes below sgfx_EmptyString_6A5F74. */
static char  sgfx_FilterPlaceholder_6A5F70[4];
static struct gui_file_filter sgfx_ImageFileFilter_618A48 = { 0, 1, { sgfx_FilterPlaceholder_6A5F70 } };
static char  sgfx_ExtensionNames_6A5CB8[20][20];

struct lec_module_vtable sgfx_ModuleVtable_618AA0 = {
    &sgfx_Init_4FF1F0,
    &sgfx_Shutdown_4FF231,
    &sgfx_Startup_4FF257,
    &sgfx_Cleanup_4FF347,
};

/* The slots take the generic struct sobj_instance; each entry whose definition
 * takes this driver's own instance type (or a narrower argument list / void
 * return) is cast to the slot type. Arguments are passed on the cdecl stack, so
 * the call is unchanged. */
struct scrobject_vtable sgfx_ObjectVtable_618AB0 = {
    &sgfx_Query_4FF351,
    (int (__cdecl *)(void **))&sgfx_Create_4FF3B6,
    (int (__cdecl *)(void **))&sgfx_Destroy_4FF465,
    (int (__cdecl *)(void *, struct sobj_instance *))&sgfx_Load_4FF501,
    (int (__cdecl *)(void *, struct sobj_instance *, int))&sgfx_Save_4FF71B,
    &sgfx_ObjCleanup_4FF901,
    &sgfx_Finalize_4FF906,
    (void (__cdecl *)(struct sobj_instance *))&sgfx_PostLoad_4FF90B,
    (int (__cdecl *)(struct sobj_instance *, int))&sgfx_Refresh_4FF910,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&sgfx_Interpolate_4FF94D,
    (int (__cdecl *)(struct sobj_instance *, struct insane_bitmap *, struct rect_xywh *, int, int))&sgfx_Render_4FFFD7,
    (int (__cdecl *)(struct sobj_instance *))&sgfx_Modify_50037A,
    (int (__cdecl *)(struct sobj_instance *))&sgfx_EditProperties_5005F6,
    (int (__cdecl *)(struct sobj_instance *))&sgfx_ImportImage_501111,
    (void (__cdecl *)(struct sobj_instance *))&sgfx_Export_5011AB,
    (int (__cdecl *)(struct sobj_instance *, int, int *, int *, int, int, int))&sgfx_TransformOverride_5011B9,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&sgfx_OnClick_5026DE,
    (int (__cdecl *)(struct sobj_instance *, int, char *, char *, int, int))&sgfx_SetProperty_5026E5,
    (int (__cdecl *)(struct sobj_instance *, int, void *, void *, void *, void *))&sgfx_GetProperty_502D50,
};

/* ------------------------------------------------------------------ */
/*  Image decode cache + bitmap transforms.                            */
/*                                                                     */
/*  The cache records (sgfx_cache_entry) hold the decoded frames for   */
/*  each distinct source image so repeated GRAPHIC objects sharing an  */
/*  image decode once. All access is gated by sgfx_LoadedCount, so the */
/*  array reads as BSS -- CacheStore initialises each slot before use. */
/* ------------------------------------------------------------------ */

struct sgfx_cache_entry sgfx_CacheEntries_6729E8[200];
int sgfx_LoadedCount_6A5F64;

/* Cache .rdata path strings (all the O_graph.c source path; distinct copies). */
static const char O_GRAPH_C_6193CC[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";
static const char O_GRAPH_C_6193F4[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";
static const char O_GRAPH_C_61956C[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";
static const char O_GRAPH_C_619594[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";
static const char O_GRAPH_C_6195BC[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";
static const char O_GRAPH_C_6195E4[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";
static const char O_GRAPH_C_619634[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";
static const char O_GRAPH_C_619684[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";

int sgfx_FreeAllGraphics_50168B(void)
{
    int result = 0;
    int j;
    int i;

    for ( i = 0; i < sgfx_LoadedCount_6A5F64; ++i )
    {
        if ( sgfx_CacheEntries_6729E8[i].filename )
            insane_Memory_708658->Free_550477(sgfx_CacheEntries_6729E8[i].filename, O_GRAPH_C_6193CC, 1203);
        sgfx_CacheEntries_6729E8[i].filename = 0;
        for ( j = 0; j < sgfx_CacheEntries_6729E8[i].frameCount; ++j )
        {
            if ( sgfx_CacheEntries_6729E8[i].framePtrs[j] )
                insane_Bitmap_70860C->Free_50DAE8(&sgfx_CacheEntries_6729E8[i].framePtrs[j]);
        }
        if ( sgfx_CacheEntries_6729E8[i].framePtrs )
            insane_Memory_708658->Free_550477(sgfx_CacheEntries_6729E8[i].framePtrs, O_GRAPH_C_6193F4, 1207);
        sgfx_CacheEntries_6729E8[i].framePtrs = 0;
        result = i + 1;
    }
    sgfx_LoadedCount_6A5F64 = 0;
    return result;
}

struct sgfx_cache_entry *__cdecl sgfx_CacheLookup_50224F(char *filePath)
{
    int j;
    int i;

    for ( i = 0; ; ++i )
    {
        if ( i >= sgfx_LoadedCount_6A5F64 )
            return 0;
        if ( !_stricmp(sgfx_CacheEntries_6729E8[i].filename, filePath) )
            break;
    }
    for ( j = 0; j < sgfx_CacheEntries_6729E8[i].frameCount; ++j )
    {
        if ( !sgfx_CacheEntries_6729E8[i].framePtrs[j] )
            return 0;
    }
    return &sgfx_CacheEntries_6729E8[i];
}

struct insane_bitmap *__cdecl sgfx_CacheGetFrame_5022F1(struct sgfx_cache_entry *cacheEntry, int frameIndex, void *outPalette)
{
    if ( !cacheEntry )
        return 0;
    if ( outPalette )
        memcpy(outPalette, cacheEntry->palette, 0x400u);
    return cacheEntry->framePtrs[frameIndex];
}

struct sgfx_cache_entry *__cdecl sgfx_CacheStore_50238C(char *filePath, int width, int height,
                                                        int colorModel, int frameCount)
{
    size_t nameLen;
    int i;
    struct sgfx_cache_entry *entry;

    if ( sgfx_LoadedCount_6A5F64 == 200 )
        return 0;
    entry = &sgfx_CacheEntries_6729E8[sgfx_LoadedCount_6A5F64++];
    nameLen = strlen(filePath);
    entry->filename = insane_Memory_708658->Alloc_55032D((int)(nameLen + 1), O_GRAPH_C_61956C, 1255);
    if ( entry->filename == 0 )
        return 0;
    strcpy(entry->filename, filePath);
    entry->framePtrs = insane_Memory_708658->Alloc_55032D(4 * frameCount, O_GRAPH_C_619594, 1258);
    if ( entry->framePtrs != 0 )
    {
        entry->width = width;
        entry->height = height;
        entry->colorModel = colorModel;
        entry->frameCount = frameCount;
        for ( i = 0; i < frameCount; ++i )
            entry->framePtrs[i] = 0;
        return entry;
    }
    else
    {
        if ( entry->filename )
            insane_Memory_708658->Free_550477(entry->filename, O_GRAPH_C_6195BC, 1260);
        entry->filename = 0;
        return 0;
    }
}

int __cdecl sgfx_CacheGetInfo_5024DD(struct sgfx_cache_entry *cacheEntry, int *outWidth,
                                     int *outHeight, int *outColorModel, int *outFrameCount)
{
    int result = 0;

    if ( cacheEntry )
    {
        if ( outWidth )
        {
            result = (int)(intptr_t)outWidth;
            *outWidth = cacheEntry->width;
        }
        if ( outHeight )
        {
            result = (int)(intptr_t)outHeight;
            *outHeight = cacheEntry->height;
        }
        if ( outColorModel )
        {
            result = (int)(intptr_t)outColorModel;
            *outColorModel = cacheEntry->colorModel;
        }
        if ( outFrameCount )
        {
            result = (int)(intptr_t)outFrameCount;
            *outFrameCount = cacheEntry->frameCount;
        }
    }
    return result;
}

int __cdecl sgfx_FlipBitmapH_50252E(struct insane_bitmap **bitmapPtr, int colorModel)
{
    struct insane_bitmap *swapTmp;
    struct insane_bitmap *workBitmap;

    if ( insane_Bitmap_70860C->Create_50D2C7(&workBitmap, (*bitmapPtr)->width, (*bitmapPtr)->height, colorModel) )
    {
        lec_LogMessage_550950("%s line %d: Can't alloc work bitmap.", O_GRAPH_C_6195E4, 1643);
        return -1;
    }
    else
    {
        bitmap_FlipHorizontal_532EFF(workBitmap, 0, 0, 0, *bitmapPtr);
        swapTmp = workBitmap;
        workBitmap = *bitmapPtr;
        *bitmapPtr = swapTmp;
        insane_Bitmap_70860C->Free_50DAE8(&workBitmap);
        return 0;
    }
}

int __cdecl sgfx_FlipBitmapV_5025BE(struct insane_bitmap **bitmapPtr, int colorModel)
{
    struct insane_bitmap *swapTmp;
    struct insane_bitmap *workBitmap;

    if ( insane_Bitmap_70860C->Create_50D2C7(&workBitmap, (*bitmapPtr)->width, (*bitmapPtr)->height, colorModel) )
    {
        lec_LogMessage_550950("%s line %d: Can't alloc work bitmap.", O_GRAPH_C_619634, 1667);
        return -1;
    }
    else
    {
        bitmap_Blit_533267(workBitmap, 0, 0, 0, *bitmapPtr, 0);
        swapTmp = workBitmap;
        workBitmap = *bitmapPtr;
        *bitmapPtr = swapTmp;
        insane_Bitmap_70860C->Free_50DAE8(&workBitmap);
        return 0;
    }
}

int __cdecl sgfx_RotateBitmap_50264E(struct insane_bitmap **bitmapPtr, int colorModel)
{
    struct insane_bitmap *swapTmp;
    struct insane_bitmap *workBitmap;

    if ( insane_Bitmap_70860C->Create_50D2C7(&workBitmap, (*bitmapPtr)->height, (*bitmapPtr)->width, colorModel) )
    {
        lec_LogMessage_550950("%s line %d: Can't alloc work bitmap.", O_GRAPH_C_619684, 1691);
        return -1;
    }
    else
    {
        bitmap_Rotate90_532B90(workBitmap, 0, 0, 0, *bitmapPtr);
        swapTmp = workBitmap;
        workBitmap = *bitmapPtr;
        *bitmapPtr = swapTmp;
        insane_Bitmap_70860C->Free_50DAE8(&workBitmap);
        return 0;
    }
}

/* ------------------------------------------------------------------ */
/*  Image decode pipeline (LoadImage + the decode-into-cache pair).    */
/* ------------------------------------------------------------------ */

/* LoadImage log-message .rdata path strings (all the O_graph.c source path). */
static const char O_GRAPH_C_619424[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";
static const char O_GRAPH_C_619488[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";
static const char O_GRAPH_C_6194D4[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";
static const char O_GRAPH_C_619520[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_graph.c";

/** @brief Copy a frame into a new bitmap of the requested colour model (bitmap_BlitUp with the
 *  palette); NULL on failure. */
static struct insane_bitmap *sgfx_CacheConvertFrame_502202(struct insane_bitmap *deadEcx, struct insane_bitmap *srcFrame, int colorModel,
                                                           unsigned short *palette)
{
    struct insane_bitmap *newFrame;

    newFrame = deadEcx;   /* dead -- overwritten by Create. */
    if ( insane_Bitmap_70860C->Create_50D2C7(&newFrame, srcFrame->width, srcFrame->height, colorModel) )
        return 0;
    bitmap_BlitUp_52EA80(newFrame, 0, 0, 0, srcFrame, palette);
    return newFrame;
}

/** @brief Convert a decoded frame to the entry's colour model and store it (and the 1024-byte palette)
 *  in the cache entry. */
static void sgfx_DecodeFrameToCache_50232D(struct sgfx_cache_entry *cacheEntry,
                                           int frameIndex, struct insane_bitmap *srcFrame,
                                           unsigned short *palette)
{
    if ( cacheEntry )
    {
        cacheEntry->framePtrs[frameIndex] = sgfx_CacheConvertFrame_502202(
                                                (struct insane_bitmap *)cacheEntry, srcFrame,
                                                cacheEntry->colorModel, palette);
        if ( cacheEntry->framePtrs[frameIndex] )
            memcpy(cacheEntry->palette, palette, 0x400u);
    }
}

int __cdecl sgfx_LoadImage_5017BC(int ebxCtx, struct sgfx_instance *instance,
                                  const char *basePath, const char *fileName, int autoSize)
{
    int flagsTmp;
    struct insane_bitmap *cachedFrame;
    struct insane_bitmap *deadEcx = 0;
    unsigned int colorModelArg;
    unsigned char paletteAlpha;
    unsigned char lut[2048];
    int swapTmp;
    struct insane_bitmap *videoInfo;
    int framesPerSet;
    void *readerHandle = 0;
    char fullPath[264];
    int status;
    struct insane_bitmap *bankFrame;
    int screenHeight;
    int screenWidth;
    int i;
    int frameIndex;
    int isNewFile;
    int height;
    int width;
    struct sgfx_cache_entry *cacheEntry;
    struct insane_bitmap *decodedFrame = 0;
    int frameCount;
    int colorModel;

    status = 0;
    instance->totalFrames = 1;
    if ( !*fileName )
        return 0;
    insane_Video_70861C->GetBounds_4E7B79(&screenWidth, &screenHeight);
    sprintf(fullPath, "%s%s", basePath, fileName);
    cacheEntry = sgfx_CacheLookup_50224F(fullPath);
    if ( cacheEntry )
    {
        isNewFile = 0;
        status = 0;
    }
    else
    {
        isNewFile = 1;
        status = insane_ReadAnim_708624->Open(&readerHandle, fullPath);
    }
    if ( !status )
    {
        if ( isNewFile )
        {
            status = insane_ReadAnim_708624->GetFrameInfo(readerHandle, &width, &height, 0, &colorModel, &frameCount);
        }
        else
        {
            sgfx_CacheGetInfo_5024DD(cacheEntry, &width, &height, &colorModel, &frameCount);
            status = 0;
        }
        if ( status )
        {
            lec_LogMessage_550950("%s line %d: Image file is mangled.", O_GRAPH_C_619520, 1612);
        }
        else
        {
            framesPerSet = 1;
            if ( isNewFile )
                cacheEntry = sgfx_CacheStore_50238C(fullPath, width, height, colorModel, frameCount);
            if ( (instance->renderFlags & 0x80) != 0 )
                ++framesPerSet;
            if ( (instance->renderFlags & 0x400) != 0 )
                ++framesPerSet;
            instance->totalFrames = (frameCount + framesPerSet - 1) / framesPerSet;
            if ( instance->imageBankHandle )
                insane_ImageBank_708620->Close_55187C((struct imagebank_handle **)&instance->imageBankHandle);
            if ( autoSize )
            {
                if ( width > screenWidth - instance->base.rect.x )
                    width = screenWidth - instance->base.rect.x;
                if ( height > screenHeight - instance->base.rect.y )
                    height = screenHeight - instance->base.rect.y;
                instance->cropLeft = 0;
                instance->cropTop = 0;
                instance->cropWidth = width;
                instance->cropHeight = height;
                if ( autoSize == 1 )
                {
                    instance->base.rect.width = width;
                    instance->base.rect.height = height;
                    flagsTmp = instance->renderFlags;
                    flagsTmp = (flagsTmp & ~0xFF) | (flagsTmp & 0xC7);
                    instance->renderFlags = flagsTmp;
                }
            }
            instance->colorModel = colorModel;
            videoInfo = insane_Video_70861C->GetInfo_4E7B9F();
            switch ( colorModel )
            {
                case 2:
                case 3:
                case 7:
                case 8:
                    if ( videoInfo->bytesPerPixel == 2 )
                        colorModel = -1;
                    break;
                case 4:
                case 9:
                    if ( (unsigned int)videoInfo->bytesPerPixel >= 3u )
                        colorModel = -1;
                    break;
                default:
                    break;
            }
            instance->imageWidth = width;
            instance->imageHeight = height;
            if ( (instance->renderFlags & 0x10) != 0 )
            {
                swapTmp = instance->imageWidth;
                instance->imageWidth = instance->imageHeight;
                instance->imageHeight = swapTmp;
            }
            if ( isNewFile )
                status = insane_Bitmap_70860C->Create_50D2C7(&decodedFrame, width, height, colorModel);
            else
                status = 0;
            if ( status )
            {
                lec_LogMessage_550950("%s line %d: Can't allocate bitmap.", O_GRAPH_C_6194D4, 1611);
            }
            else
            {
                status = insane_ImageBank_708620->Open_5516DD(
                          (struct imagebank_handle **)&instance->imageBankHandle,
                          instance->base.rect.width,
                          instance->base.rect.height,
                          frameCount,
                          1,
                          colorModel,
                          1);
                if ( status )
                {
                    lec_LogMessage_550950("%s line %d: Can't allocate bitmaps.", O_GRAPH_C_619488, 1607);
                }
                else
                {
                    for ( frameIndex = 0; frameIndex < frameCount; ++frameIndex )
                    {
                        bankFrame = insane_ImageBank_708620->AcquireBitmap_551E27((struct imagebank_handle *)(intptr_t)instance->imageBankHandle, frameIndex, 6);
                        if ( !bankFrame )
                        {
                            lec_LogMessage_550950("%s line %d: Not enough memory to load all images frames.", O_GRAPH_C_619424, 1489);
                            status = -1;
                            break;
                        }
                        if ( isNewFile )
                        {
                            status = insane_ReadAnim_708624->GetFrame(readerHandle, decodedFrame,
                                                                      (hal_color_rgba *)instance->palette);
                            if (status)
                            {
                                /* Guard: a picture that cannot be decoded is not drawn. The original returns 0 and
                                   draws the frame of the image bank that was never filled. */
                                insane_ImageBank_708620->Close_55187C(
                                    (struct imagebank_handle **)&instance->imageBankHandle);
                                break;
                            }
                            sgfx_DecodeFrameToCache_50232D(cacheEntry, frameIndex, decodedFrame, (unsigned short *)instance->palette);
                        }
                        else
                        {
                            colorModelArg = (unsigned int)colorModel;
                            cachedFrame = sgfx_CacheGetFrame_5022F1(cacheEntry, frameIndex, instance->palette);
                            decodedFrame = sgfx_CacheConvertFrame_502202(deadEcx, cachedFrame, (int)colorModelArg, (unsigned short *)instance->palette);
                        }
                        if ( autoSize )
                            instance->transparentColor = *(unsigned char *)decodedFrame->pixels;
                        if ( (instance->renderFlags & 0x1000) != 0 )
                        {
                            if ( (instance->renderFlags & 0x2000) != 0 )
                            {
                                if ( (instance->renderFlags & 0x4000) != 0 )
                                {
                                    for ( i = 0; i < 256; ++i )
                                    {
                                        if ( instance->palette[i].a )
                                        {
                                            instance->palette[i].r = (unsigned char)(-1
                                                - 255 * (255 - instance->palette[i].r) / instance->palette[i].a);
                                            instance->palette[i].g = (unsigned char)(-1
                                                - 255 * (255 - instance->palette[i].g) / instance->palette[i].a);
                                            ebxCtx = instance->palette[i].a;
                                            instance->palette[i].b = (unsigned char)(-1 - 255 * (255 - instance->palette[i].b) / ebxCtx);
                                        }
                                    }
                                }
                                else
                                {
                                    for ( i = 0; i < 256; ++i )
                                    {
                                        if ( instance->palette[i].a )
                                        {
                                            instance->palette[i].r = (unsigned char)(255 * instance->palette[i].r / instance->palette[i].a);
                                            instance->palette[i].g = (unsigned char)(255 * instance->palette[i].g / instance->palette[i].a);
                                            ebxCtx = instance->palette[i].a;
                                            instance->palette[i].b = (unsigned char)(255 * instance->palette[i].b / ebxCtx);
                                        }
                                    }
                                }
                            }
                        }
                        else
                        {
                            for ( i = 0; i < 256; ++i )
                            {
                                if ( (instance->renderFlags & 4) != 0 && i == instance->transparentColor )
                                    paletteAlpha = 0;
                                else
                                    paletteAlpha = (unsigned char)-1;
                                instance->palette[i].a = paletteAlpha;
                            }
                        }
                        bitmap_ApplyColorIntensity_51D12D(
                            (struct hal_color_rgba *)instance->palette,
                            256,
                            instance->contrast,
                            instance->brightness,
                            (const struct hal_color_rgba *)instance->palette);
                        for ( i = 0; i < 256; ++i )
                            instance->flippedPalette[i] = instance->palette[i];
                        bitmap_ApplyColorIntensity_51D12D(
                            (struct hal_color_rgba *)instance->flippedPalette, 256, 45, 45,
                            (const struct hal_color_rgba *)instance->flippedPalette);
                        if ( (instance->renderFlags & 0x10) != 0 )
                            sgfx_RotateBitmap_50264E(&decodedFrame, colorModel);
                        if ( (instance->renderFlags & 0x20) == 0 || (instance->renderFlags & 8) != 0 )
                        {
                            if ( (instance->renderFlags & 0x20) != 0 )
                            {
                                sgfx_FlipBitmapV_5025BE(&decodedFrame, colorModel);
                            }
                            else if ( (instance->renderFlags & 8) != 0 )
                            {
                                sgfx_FlipBitmapH_50252E(&decodedFrame, colorModel);
                            }
                        }
                        else
                        {
                            sgfx_FlipBitmapV_5025BE(&decodedFrame, colorModel);
                            sgfx_FlipBitmapH_50252E(&decodedFrame, colorModel);
                        }
                        if ( instance->base.rect.width == instance->cropWidth && instance->base.rect.height == instance->cropHeight )
                        {
                            bitmap_BlitUp_52EA80(bankFrame,
                                0,
                                -instance->cropLeft,
                                -instance->cropTop,
                                decodedFrame,
                                (unsigned short *)instance->palette);
                        }
                        else if ( (instance->renderFlags & 1) != 0 )
                        {
                            bitmap_ScaleBlit_532AE0(
                                bankFrame,
                                0,
                                0,
                                0,
                                instance->base.rect.width,
                                instance->base.rect.height,
                                decodedFrame,
                                instance->cropLeft,
                                instance->cropTop,
                                instance->cropWidth,
                                instance->cropHeight);
                        }
                        else
                        {
                            bitmap_BuildColorRangeLUT_51C842((struct bitmap_ColorRange *)lut,
                                                             (const struct hal_color_rgba *)instance->palette, 0, 256);
                            bitmap_ColorRangeLUT_6A5F60 = (struct bitmap_ColorRange *)lut;
                            bitmap_ScaleBlitPalette_532640(
                                bankFrame,
                                decodedFrame,
                                0,
                                0,
                                bankFrame->width,
                                bankFrame->height,
                                instance->cropLeft,
                                instance->cropTop,
                                instance->cropWidth,
                                instance->cropHeight,
                                (const struct hal_color_rgba *)instance->palette,
                                0,
                                256);
                            bitmap_ColorRangeLUT_6A5F60 = 0;
                        }
                    }
                }
                insane_Bitmap_70860C->Free_50DAE8(&decodedFrame);
            }
        }
        if ( isNewFile )
            insane_ReadAnim_708624->Close(&readerHandle);
    }
    return status;
}

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl sgfx_Init_4FF1F0(struct lec_share *share, void *param)
{
    sgfx_Share_6729C8 = share;
    sgfx_Param_6A5E4C = param;
    share->RegisterService_50BB16((char *)LECMODULE_SWE_GRAPHIC_619140, &sgfx_ModuleVtable_618AA0);
    sgfx_Share_6729C8->RegisterService_50BB16((char *)SCROBJECT_GRAPHIC_619158, &sgfx_ObjectVtable_618AB0);
    return 0;
}

int sgfx_Shutdown_4FF231(void)
{
    sgfx_Share_6729C8->UnregisterService_50BBDE((char *)SCROBJECT_GRAPHIC_61916C);
    return sgfx_Share_6729C8->UnregisterService_50BBDE((char *)LECMODULE_SWE_GRAPHIC_619180);
}

int sgfx_Startup_4FF257(void)
{
    char *anyExtName;
    char *extName;

    for ( sgfx_ImageFileFilter_618A48.filterCount = 0; sgfx_ImageFileFilter_618A48.filterCount < 19; ++sgfx_ImageFileFilter_618A48.filterCount )
    {
        extName = insane_ReadAnim_708624->GetInfo(sgfx_ImageFileFilter_618A48.filterCount + 100);
        if ( !extName || !*extName )
            break;
        sprintf(sgfx_ExtensionNames_6A5CB8[sgfx_ImageFileFilter_618A48.filterCount], S_619198, extName);
        sgfx_ImageFileFilter_618A48.filters[sgfx_ImageFileFilter_618A48.filterCount] = sgfx_ExtensionNames_6A5CB8[sgfx_ImageFileFilter_618A48.filterCount];
    }
    sgfx_ImageFileFilter_618A48.filters[sgfx_ImageFileFilter_618A48.filterCount] = sgfx_ExtensionNames_6A5CB8[sgfx_ImageFileFilter_618A48.filterCount];
    anyExtName = sgfx_ExtensionNames_6A5CB8[sgfx_ImageFileFilter_618A48.filterCount++];
    strcpy(anyExtName, ANY_EXTENSION_61919C);
    sgfx_ImageFileFilter_618A48.defaultIndex = sgfx_ImageFileFilter_618A48.filterCount - 1;
    return 0;
}

int sgfx_Cleanup_4FF347(void)
{
    return sgfx_FreeAllGraphics_50168B();
}

/* ------------------------------------------------------------------ */
/*  SCROBJECT vtable -- metadata + lifecycle.                          */
/* ------------------------------------------------------------------ */

char *__cdecl sgfx_Query_4FF351(int command)
{
    char *result;

    switch ( command )
    {
        case 0:  result = GRAPHIC_6191A4; break;
        case 1:  result = GRAPHIC_SCREEN_OBJECT_SHORT_DESCRIPTION_6191AC; break;
        case 2:  result = GRAPHIC_SCREEN_OBJECT_LONG_DESCRIPTION_6191D8; break;
        case 3:  result = GRPH_619204; break;
        case 4:  result = GRAPHIC_61920C; break;
        case 5:  result = aG_61920A; break;
        default: result = sgfx_EmptyString_6A5F74; break;
    }
    return result;
}

int __cdecl sgfx_Create_4FF3B6(struct sgfx_instance **outInstance)
{
    struct sgfx_instance *instance;

    *outInstance = insane_Memory_708658->Alloc_55032D(2932, O_GRAPH_C_619214, 225);
    if ( *outInstance == 0 )
        return (*outInstance != 0) - 1;
    instance = *outInstance;
    memset(*outInstance, 0, 2932);
    instance->renderFlags = 1;
    instance->prevOffsetX = -1;
    instance->prevOffsetY = -1;
    instance->alphaStart = 255;
    instance->alphaEnd = 255;
    instance->totalFrames = 1;
    return 0;
}

int __cdecl sgfx_Destroy_4FF465(struct sgfx_instance **handle)
{
    struct sgfx_instance *object;

    object = *handle;
    if ( !handle )
        return (int)lec_LogMessage_550950("%s line %d: Free Null handle.", O_GRAPH_C_61923C, 253);
    if ( !object )
        return (int)lec_LogMessage_550950("%s line %d: Free Null object.", O_GRAPH_C_619284, 254);
    if ( object->imageBankHandle )
        insane_ImageBank_708620->Close_55187C((struct imagebank_handle **)&object->imageBankHandle);
    if ( *handle )
        insane_Memory_708658->Free_550477(*handle, O_GRAPH_C_6192CC, 258);
    *handle = 0;
    return (int)handle;
}

int __cdecl sgfx_Load_4FF501(void *file, struct sgfx_instance *instance)
{
    char *altPathText;
    char *imagePathText;
    char line[80];
    struct sgfx_instance *graphic;

    graphic = instance;
    insane_File_708644->ReadLine_51D467(file, line, 79);
    insane_File_708644->ReadLine_51D467(file, line, 79);
    sscanf(line, "%d %d %d %d", &graphic->cropLeft, &graphic->cropTop, &graphic->cropWidth, &graphic->cropHeight);
    insane_File_708644->ReadLine_51D467(file, line, 79);
    sscanf(line, "%d %d %d %d", &graphic->horizSlide, &graphic->vertSlide, &graphic->alphaStart, &graphic->alphaEnd);
    insane_File_708644->ReadLine_51D467(file, line, 79);
    sscanf(line, "%d %d", &graphic->brightness, &graphic->contrast);
    insane_File_708644->ReadLine_51D467(file, line, 79);
    sscanf(line, "%d %ld", &graphic->transparentColor, &graphic->renderFlags);
    insane_File_708644->ReadLine_51D467(file, line, 79);
    sscanf(line, "%d %d %d %d", &graphic->animMode, &graphic->animFps, &graphic->fwdLoopDelay, &graphic->revLoopDelay);
    insane_File_708644->ReadLine_51D467(file, line, 79);
    insane_File_708644->ReadLine_51D467(file, line, 79);
    insane_File_708644->ReadLine_51D467(file, line, 79);
    altPathText = str_SkipTokens_505307(line, 0);
    str_TrimString_505220(graphic->altImagePath, altPathText);
    insane_File_708644->ReadLine_51D467(file, line, 79);
    imagePathText = str_SkipTokens_505307(line, 0);
    /* Guard: the trimmed line is cut to imagePath[64]. */
    str_TrimStringTo(graphic->imagePath, sizeof(graphic->imagePath), imagePathText);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Lifecycle no-ops (empty bodies in the binary).                     */
/* ------------------------------------------------------------------ */

void sgfx_ObjCleanup_4FF901(void)
{
    /* no-op in the binary */
}

void sgfx_Finalize_4FF906(void)
{
    /* no-op in the binary */
}

void sgfx_PostLoad_4FF90B(void)
{
    /* no-op in the binary */
}

/* ------------------------------------------------------------------ */
/*  Content path -- Refresh / Interpolate / Render.                     */
/* ------------------------------------------------------------------ */

int __cdecl sgfx_Refresh_4FF910(struct sgfx_instance *instance)
{
    int result;

    result = sgfx_LoadImage_5017BC(0, instance, instance->altImagePath, instance->imagePath, 0);
    instance->drawn = 0;
    return result;
}

int __cdecl sgfx_Interpolate_4FF94D(struct sgfx_instance *instance, int progress, int forceRedraw, int currentTime)
{
    int accumFloor;
    int accumCapped;
    int holdModeAlt;
    int holdMode;
    int elapsedMs;
    int frameMs;
    int offsetY;
    int offsetX;
    unsigned char alpha;
    int oldAnimFrame;
    int stateBits;

    stateBits = ((instance->base.stateFlags & SOBJ_STATE_PRESSED) != 0 ? 2 : 0) | ((instance->base.stateFlags & SOBJ_STATE_SELECTED) != 0);
    if ( (instance->renderFlags & 0x8000) != 0 )
    {
        holdMode = stateBits + 1;
    }
    else
    {
        if ( (instance->renderFlags & 0x10000) != 0 )
            holdModeAlt = (stateBits == 2) + 1;
        else
            holdModeAlt = 0;
        holdMode = holdModeAlt;
    }
    oldAnimFrame = instance->animFrame;
    if ( instance->animMode && instance->animFps )
    {
        frameMs = 1000 / instance->animFps;
        elapsedMs = instance->timeAccum + currentTime - instance->lastTime;
        if ( elapsedMs >= 0 )
        {
            if ( elapsedMs < frameMs )
            {
                instance->timeAccum = elapsedMs;
            }
            else
            {
                instance->timeAccum = elapsedMs - frameMs;
                if ( instance->timeAccum <= 100 )
                {
                    if ( instance->timeAccum >= 0 )
                        accumFloor = instance->timeAccum;
                    else
                        accumFloor = 0;
                    accumCapped = accumFloor;
                }
                else
                {
                    accumCapped = 100;
                }
                instance->timeAccum = accumCapped;
                switch ( instance->animMode )
                {
                    case 1:
                        if ( holdMode != 1 || instance->animFrame )
                        {
                            if ( instance->animFrame >= instance->totalFrames - 1 )
                            {
                                if ( ++instance->delayCounter >= instance->fwdLoopDelay )
                                    instance->animFrame = 0;
                            }
                            else
                            {
                                ++instance->animFrame;
                                instance->delayCounter = 0;
                            }
                        }
                        break;
                    case 2:
                        if ( instance->animFrame <= 0 )
                        {
                            if ( holdMode != 1 && ++instance->delayCounter >= instance->revLoopDelay )
                                instance->animFrame = instance->totalFrames - 1;
                        }
                        else
                        {
                            --instance->animFrame;
                            instance->delayCounter = 0;
                        }
                        break;
                    case 3:
                        if ( holdMode )
                        {
                            if ( holdMode == 1 )
                                instance->pingpongDir = 1;
                            else if ( holdMode == 2 )
                                instance->pingpongDir = 0;
                        }
                        if ( instance->pingpongDir )
                        {
                            if ( instance->animFrame <= 0 )
                            {
                                if ( holdMode != 1 && ++instance->delayCounter >= instance->revLoopDelay )
                                    instance->pingpongDir = 0;
                            }
                            else
                            {
                                --instance->animFrame;
                                instance->delayCounter = 0;
                            }
                        }
                        else if ( instance->animFrame >= instance->totalFrames - 1 )
                        {
                            if ( holdMode != 2 && ++instance->delayCounter >= instance->fwdLoopDelay )
                                instance->pingpongDir = 1;
                        }
                        else
                        {
                            ++instance->animFrame;
                            instance->delayCounter = 0;
                        }
                        break;
                    case 4:
                        if ( holdMode != 1 )
                            instance->animFrame = (int)random_Range_550A30(instance->totalFrames);
                        break;
                    default:
                        break;
                }
            }
        }
        else
        {
            instance->timeAccum = 0;
        }
        instance->lastTime = currentTime;
    }
    alpha = (unsigned char)((((instance->alphaEnd - instance->alphaStart) * progress) >> 16) + instance->alphaStart);
    offsetX = instance->horizSlide - ((instance->horizSlide * progress) >> 16);
    offsetY = instance->vertSlide - ((instance->vertSlide * progress) >> 16);
    if ( !instance->drawn
      || offsetX != instance->prevOffsetX
      || offsetY != instance->prevOffsetY
      || alpha != instance->prevAlpha
      || (stateBits & 3) != (instance->prevFlags & 3)
        && ((instance->base.stateFlags & 0xE00) == 0x600 || (instance->base.stateFlags & 0xE00) == 0x800)
      || (stateBits & 1) != (instance->prevFlags & 1) && (instance->renderFlags & 0x180) != 0
      || (stateBits & 2) != (instance->prevFlags & 2) && (instance->renderFlags & 0xC00) != 0
      || instance->animFrame != oldAnimFrame
      || forceRedraw )
    {
        dirtyrect_AddRectMerge_50309C(&instance->dirtyRect);
        instance->dirtyRect.x = offsetX + instance->base.rect.x - instance->base.borderThickness - instance->base.borderSpacing;
        instance->dirtyRect.y = offsetY + instance->base.rect.y - instance->base.borderThickness - instance->base.borderSpacing;
        instance->dirtyRect.width = instance->base.borderSpacing
                                  + instance->base.borderThickness
                                  + instance->base.borderSpacing
                                  + instance->base.borderThickness
                                  + instance->base.rect.width;
        instance->dirtyRect.height = instance->base.borderSpacing
                                   + instance->base.borderThickness
                                   + instance->base.borderSpacing
                                   + instance->base.borderThickness
                                   + instance->base.rect.height;
        dirtyrect_AddRectMerge_50309C(&instance->dirtyRect);
    }
    if ( progress == 0x10000 )
    {
        instance->horizSlide = 0;
        instance->vertSlide = 0;
        instance->base.startTime = 0;
        instance->base.duration = 0;
        instance->drawn = 0;
    }
    instance->drawn = 1;
    instance->prevOffsetX = offsetX;
    instance->prevOffsetY = offsetY;
    instance->prevAlpha = alpha;
    instance->prevFlags = stateBits;
    return (int)(intptr_t)instance;
}

int __cdecl sgfx_Render_4FFFD7(struct sgfx_instance *instance,
                               struct insane_bitmap *canvas, struct rect_xywh *clipRect,
                               int editColor, int addDirtyRect)
{
    void *retVal;
    int frameBase;
    struct rect_xywh drawRect;
    struct sgfx_instance *graphic;
    struct insane_bitmap *frameBitmap;

    (void)editColor; (void)addDirtyRect;

    graphic = instance;
    /* Compute the border draw rect; intersect with the clip only when one is
       supplied, skipping the draw if the intersection is empty. (The original
       folded this into a comma-in-condition, leaving drawRect uninitialised when
       clipRect is NULL; hoisted -- as in stxt_Render -- so it is always valid.) */
    drawRect.x = graphic->prevOffsetX + graphic->base.rect.x
             - graphic->base.borderSpacing - graphic->base.borderThickness;
    drawRect.y = graphic->prevOffsetY + graphic->base.rect.y
             - graphic->base.borderSpacing - graphic->base.borderThickness;
    drawRect.width = graphic->base.rect.width
                 + 2 * (graphic->base.borderThickness + graphic->base.borderSpacing);
    drawRect.height = graphic->base.rect.height
                  + 2 * (graphic->base.borderThickness + graphic->base.borderSpacing);
    if ( clipRect && rect_IntersectRect_5507E3(&drawRect, &drawRect, clipRect) != 0 )
        return 0;   /* disjoint from the clip (IntersectRect returns -1) -> nothing to draw */
    sobj_DrawBackground_4F09A7(
        &graphic->base,
        canvas,
        &drawRect,
        graphic->prevOffsetX + graphic->base.rect.x,
        graphic->prevOffsetY + graphic->base.rect.y,
        graphic->base.rect.width,
        graphic->base.rect.height,
        (int)((SGFX_HIBYTE(graphic->base.backColor) * (unsigned int)graphic->prevAlpha) >> 8));
    sobj_DrawFrame_4F0C44(
        &graphic->base,
        canvas,
        &drawRect,
        graphic->prevOffsetX + graphic->base.rect.x,
        graphic->prevOffsetY + graphic->base.rect.y,
        graphic->base.rect.width,
        graphic->base.rect.height,
        (int)((SGFX_HIBYTE(graphic->base.borderColor) * (unsigned int)graphic->prevAlpha) >> 8));
    retVal = graphic;
    if ( (graphic->base.stateFlags & 0xE00) != 0x800 || (graphic->base.stateFlags & SOBJ_STATE_SELECTED) == 0 )
    {
        if ( graphic->imageBankHandle )
        {
            frameBase = 0;
            if ( (graphic->renderFlags & 0x80) != 0 && (graphic->prevFlags & 1) != 0 )
                frameBase = graphic->totalFrames;
            if ( (graphic->renderFlags & 0x400) != 0 && (graphic->prevFlags & 2) != 0 )
                frameBase += graphic->totalFrames;
            frameBitmap = insane_ImageBank_708620->AcquireBitmap_551E27(
                            (struct imagebank_handle *)(intptr_t)graphic->imageBankHandle,
                            frameBase + graphic->animFrame,
                            5);
            if ( frameBitmap )
            {
                if ( graphic->prevAlpha < 254 || (graphic->renderFlags & 0x1004) != 0 )
                {
                    if ( (graphic->renderFlags & 0x100) != 0 && (graphic->prevFlags & 1) != 0
                      || (graphic->renderFlags & 0x800) != 0 && (graphic->prevFlags & 2) != 0 )
                    {
                        return (int)(intptr_t)bitmap_Composite_52EE70(canvas, &drawRect,
                                   graphic->prevOffsetX + graphic->base.rect.x,
                                   graphic->prevOffsetY + graphic->base.rect.y,
                                   frameBitmap, graphic->flippedPalette,
                                   (unsigned short)graphic->prevAlpha);
                    }
                    else
                    {
                        return (int)(intptr_t)bitmap_Composite_52EE70(canvas, &drawRect,
                                   graphic->prevOffsetX + graphic->base.rect.x,
                                   graphic->prevOffsetY + graphic->base.rect.y,
                                   frameBitmap, graphic->palette,
                                   (unsigned short)graphic->prevAlpha);
                    }
                }
                else if ( (graphic->renderFlags & 0x100) != 0 && (graphic->prevFlags & 1) != 0
                       || (graphic->renderFlags & 0x800) != 0 && (graphic->prevFlags & 2) != 0 )
                {
                    return (int)(intptr_t)bitmap_BlitUp_52EA80(canvas, &drawRect,
                               graphic->prevOffsetX + graphic->base.rect.x,
                               graphic->prevOffsetY + graphic->base.rect.y,
                               frameBitmap, (unsigned short *)graphic->flippedPalette);
                }
                else
                {
                    return (int)(intptr_t)bitmap_BlitUp_52EA80(canvas, &drawRect,
                               graphic->prevOffsetX + graphic->base.rect.x,
                               graphic->prevOffsetY + graphic->base.rect.y,
                               frameBitmap, (unsigned short *)graphic->palette);
                }
            }
        }
    }
    return (int)(intptr_t)retVal;
}

/* ------------------------------------------------------------------ */
/*  Save, editor slots, drag-transform, property accessors.            */
/* ------------------------------------------------------------------ */

/* sgfx_Save serialization format strings (O_Graph.c .rdata; the 1-char ones
   render empty in the data export -- decoded from the binary). */
static const char asc_619328[]        = "\t";            /* per-level indent unit */
static const char S_GRAPHIC_61932C[]  = "%sGRAPHIC\n";
static const char S__D__D__D__D_619338[] = "%s\t%d %d %d %d\n";
static const char S__D__D__D__D_619348[] = "%s\t%d %d %d %d\n";
static const char S__D__D_619358[]    = "%s\t%d %d\n";
static const char S__D__LD_619364[]   = "%s\t%d %ld\n";
static const char S__D__D__D__D_619370[] = "%s\t%d %d %d %d\n";
static const char asc_619380[]        = "\n";
static const char asc_619384[]        = "\n";
static const char S__S_619388[]       = "%s\t%s\n";
static const char S__S_619390[]       = "%s\t%s\n";

/* TransformOverride drag-snapshot scratch (O_Graph.c .bss). */
static int sgfx_MouseX_6729C0;
static int sgfx_SnapRefMouseX_6729C4;
static int sgfx_SnapCropLeft_6729D0;
static int sgfx_SnapCropTop_6729D4;
static int sgfx_SnapCropWidth_6729D8;
static int sgfx_SnapCropHeight_6729DC;
static int sgfx_SnapRefMouseY_6729E0;
static int sgfx_SnapRectX_6A5CA8;
static int sgfx_SnapRectY_6A5CAC;
static int sgfx_SnapRectW_6A5CB0;
static int sgfx_SnapRectH_6A5CB4;
static int sgfx_MouseY_6A5E50;

/* game_GetTime_4EC133 is game.lib's GetTime builtin (returns
 * game_State.elapsedTimeMs, the same frame clock sobj_Interpolate compares
 * against). sgfx sits below game.lib, so it is declared here and resolved at
 * the exe link -- the faithful reverse edge the binary's O_Graph.c uses to
 * timestamp a slide's startTime (propId 268: startTime = delay + GetTime()).
 * It must return the real frame clock: on a view loaded skip-to-end
 * (ViewForward / ViewGoto(flags&1)) the clock is already 100000, and a
 * startTime near zero would snap those slides to their final state. */
extern int game_GetTime_4EC133(void);

int __cdecl sgfx_Save_4FF71B(void *file, struct sgfx_instance *instance, int indent)
{
    int i;
    char indentText[80];

    indentText[0] = 0;
    for ( i = 0; i < indent; ++i )
        strcat(indentText, asc_619328);
    insane_File_708644->Printf_51D50C(file, (char *)S_GRAPHIC_61932C, indentText);
    insane_File_708644->Printf_51D50C(file, (char *)S__D__D__D__D_619338, indentText,
                                      instance->cropLeft, instance->cropTop,
                                      instance->cropWidth, instance->cropHeight);
    insane_File_708644->Printf_51D50C(file, (char *)S__D__D__D__D_619348, indentText,
                                      instance->horizSlide, instance->vertSlide,
                                      instance->alphaStart, instance->alphaEnd);
    insane_File_708644->Printf_51D50C(file, (char *)S__D__D_619358, indentText,
                                      instance->brightness, instance->contrast);
    insane_File_708644->Printf_51D50C(file, (char *)S__D__LD_619364, indentText,
                                      instance->transparentColor, instance->renderFlags);
    insane_File_708644->Printf_51D50C(file, (char *)S__D__D__D__D_619370, indentText,
                                      instance->animMode, instance->animFps,
                                      instance->fwdLoopDelay, instance->revLoopDelay);
    insane_File_708644->Printf_51D50C(file, (char *)asc_619380);
    insane_File_708644->Printf_51D50C(file, (char *)asc_619384);
    insane_File_708644->Printf_51D50C(file, (char *)S__S_619388, indentText, instance->altImagePath);
    insane_File_708644->Printf_51D50C(file, (char *)S__S_619390, indentText, instance->imagePath);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Editor property dialogs (FormDialog-driven in the original; stubs  */
/*  in the playable build).                                            */
/* ------------------------------------------------------------------ */

/* The FormDialog / ChoiceDialog slots in services.h are under-specified
   placeholders; call them through casts matching the real shapes. The slot resolves to gui.lib's vtable at the exe -- sgfx.lib never
   links gui. */
typedef int(__cdecl *sgfx_FormDialogFn)(void *colors, struct gui_form_def *formDef);
typedef int(__cdecl *sgfx_ChoiceDialogFn)(void *colors, char *title, int count, char **choices, int dflt);

#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl sgfx_Modify_50037A(struct sgfx_instance *instance)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl sgfx_EditProperties_5005F6(struct sgfx_instance *instance)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl sgfx_ImportImage_501111(struct sgfx_instance *instance)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

struct sgfx_instance *__cdecl sgfx_Export_5011AB(struct sgfx_instance *instance)
{
    return instance;
}

int __cdecl sgfx_TransformOverride_5011B9(struct sgfx_instance *instance, int handleId,
                                          int *mouseX, int *mouseY, int screenW, int screenH, int init)
{
    int cropDy;
    int imageHeight;
    int cropDx;
    int imageWidth;
    int appliedDy;
    int appliedDx;

    (void)screenW; (void)screenH;

    sgfx_MouseX_6729C0 = *mouseX;
    sgfx_MouseY_6A5E50 = *mouseY;
    if ( init )
    {
        sgfx_SnapCropLeft_6729D0 = instance->cropLeft;
        sgfx_SnapCropTop_6729D4 = instance->cropTop;
        sgfx_SnapCropWidth_6729D8 = instance->cropWidth;
        sgfx_SnapCropHeight_6729DC = instance->cropHeight;
        sgfx_SnapRectX_6A5CA8 = instance->base.rect.x;
        sgfx_SnapRectY_6A5CAC = instance->base.rect.y;
        sgfx_SnapRectW_6A5CB0 = instance->base.rect.width;
        sgfx_SnapRectH_6A5CB4 = instance->base.rect.height;
        sgfx_SnapRefMouseX_6729C4 = sgfx_MouseX_6729C0;
        sgfx_SnapRefMouseY_6729E0 = sgfx_MouseY_6A5E50;
        return 0;
    }
    else
    {
        if ( insane_Keyboard_70864C->IsKeyDown_4E8DA6(358) || !instance->imageBankHandle || handleId < 1 || handleId > 4 )
        {
            instance->cropLeft = sgfx_SnapCropLeft_6729D0;
            instance->cropTop = sgfx_SnapCropTop_6729D4;
            instance->cropWidth = sgfx_SnapCropWidth_6729D8;
            instance->cropHeight = sgfx_SnapCropHeight_6729DC;
        }
        else
        {
            imageWidth = instance->imageWidth;
            imageHeight = instance->imageHeight;
            cropDx = sgfx_SnapCropWidth_6729D8 * (sgfx_MouseX_6729C0 - sgfx_SnapRefMouseX_6729C4) / sgfx_SnapRectW_6A5CB0;
            appliedDx = cropDx;
            cropDy = sgfx_SnapCropHeight_6729DC * (sgfx_MouseY_6A5E50 - sgfx_SnapRefMouseY_6729E0) / sgfx_SnapRectH_6A5CB4;
            appliedDy = cropDy;
            switch ( handleId )
            {
                case 1:
                    if ( cropDx + sgfx_SnapCropLeft_6729D0 < 0 )
                        appliedDx = -sgfx_SnapCropLeft_6729D0;
                    if ( sgfx_SnapCropWidth_6729D8 - appliedDx < 1 )
                        appliedDx = sgfx_SnapCropWidth_6729D8 - 1;
                    if ( cropDy + sgfx_SnapCropTop_6729D4 < 0 )
                        appliedDy = -sgfx_SnapCropTop_6729D4;
                    if ( sgfx_SnapCropHeight_6729DC - appliedDy < 1 )
                        appliedDy = sgfx_SnapCropHeight_6729DC - 1;
                    instance->cropLeft = appliedDx + sgfx_SnapCropLeft_6729D0;
                    instance->cropTop = appliedDy + sgfx_SnapCropTop_6729D4;
                    instance->cropWidth = sgfx_SnapCropWidth_6729D8 - appliedDx;
                    instance->cropHeight = sgfx_SnapCropHeight_6729DC - appliedDy;
                    break;
                case 2:
                    if ( cropDx + sgfx_SnapCropWidth_6729D8 + sgfx_SnapCropLeft_6729D0 > imageWidth )
                        appliedDx = imageWidth - sgfx_SnapCropLeft_6729D0 - sgfx_SnapCropWidth_6729D8;
                    if ( appliedDx + sgfx_SnapCropWidth_6729D8 < 1 )
                        appliedDx = 1 - sgfx_SnapCropWidth_6729D8;
                    if ( cropDy + sgfx_SnapCropTop_6729D4 < 0 )
                        appliedDy = -sgfx_SnapCropTop_6729D4;
                    if ( sgfx_SnapCropHeight_6729DC - appliedDy < 1 )
                        appliedDy = sgfx_SnapCropHeight_6729DC - 1;
                    instance->cropWidth = appliedDx + sgfx_SnapCropWidth_6729D8;
                    instance->cropTop = appliedDy + sgfx_SnapCropTop_6729D4;
                    instance->cropHeight = sgfx_SnapCropHeight_6729DC - appliedDy;
                    break;
                case 3:
                    if ( cropDx + sgfx_SnapCropWidth_6729D8 + sgfx_SnapCropLeft_6729D0 > imageWidth )
                        appliedDx = imageWidth - sgfx_SnapCropLeft_6729D0 - sgfx_SnapCropWidth_6729D8;
                    if ( appliedDx + sgfx_SnapCropWidth_6729D8 < 1 )
                        appliedDx = 1 - sgfx_SnapCropWidth_6729D8;
                    if ( cropDy + sgfx_SnapCropHeight_6729DC + sgfx_SnapCropTop_6729D4 > imageHeight )
                        appliedDy = imageHeight - sgfx_SnapCropTop_6729D4 - sgfx_SnapCropHeight_6729DC;
                    if ( appliedDy + sgfx_SnapCropHeight_6729DC < 1 )
                        appliedDy = 1 - sgfx_SnapCropHeight_6729DC;
                    instance->cropWidth = appliedDx + sgfx_SnapCropWidth_6729D8;
                    instance->cropHeight = appliedDy + sgfx_SnapCropHeight_6729DC;
                    break;
                case 4:
                    if ( cropDx + sgfx_SnapCropLeft_6729D0 < 0 )
                        appliedDx = -sgfx_SnapCropLeft_6729D0;
                    if ( sgfx_SnapCropWidth_6729D8 - appliedDx < 1 )
                        appliedDx = sgfx_SnapCropWidth_6729D8 - 1;
                    if ( cropDy + sgfx_SnapCropHeight_6729DC + sgfx_SnapCropTop_6729D4 > imageHeight )
                        appliedDy = imageHeight - sgfx_SnapCropTop_6729D4 - sgfx_SnapCropHeight_6729DC;
                    if ( appliedDy + sgfx_SnapCropHeight_6729DC < 1 )
                        appliedDy = 1 - sgfx_SnapCropHeight_6729DC;
                    instance->cropLeft = appliedDx + sgfx_SnapCropLeft_6729D0;
                    instance->cropWidth = sgfx_SnapCropWidth_6729D8 - appliedDx;
                    instance->cropHeight = appliedDy + sgfx_SnapCropHeight_6729DC;
                    break;
                default:
                    break;
            }
            if ( appliedDx != cropDx )
                *mouseX = sgfx_SnapRefMouseX_6729C4 + appliedDx * sgfx_SnapRectW_6A5CB0 / sgfx_SnapCropWidth_6729D8;
            if ( appliedDy != cropDy )
                *mouseY = sgfx_SnapRefMouseY_6729E0 + appliedDy * sgfx_SnapRectH_6A5CB4 / sgfx_SnapCropHeight_6729DC;
        }
        return 0;
    }
}

int sgfx_OnClick_5026DE(void)
{
    return 0;
}

int __cdecl sgfx_SetProperty_5026E5(struct sgfx_instance *instance, int propId,
                                    char *arg1, char *arg2, int arg3, int arg4)
{
    int flagsH;
    int flagsRot;
    int flagsV;
    int oldRenderFlags;
    int p1 = (int)(intptr_t)arg1;   /* numeric value of arg1 (when int) */
    int p2 = (int)(intptr_t)arg2;

    if ( propId <= 268 )
    {
        if ( propId == 268 )
        {
            instance->horizSlide = instance->base.rect.x - p1;
            instance->vertSlide = instance->base.rect.y - p2;
            instance->base.rect.x = p1;
            instance->base.rect.y = p2;
            instance->base.startTime = arg3 + game_GetTime_4EC133();
            instance->base.duration = arg4;
            instance->drawn = 0;
        }
        else
        {
            switch ( propId )
            {
                case 1:
                    if ( _stricmp(arg1, instance->altImagePath)
                      || _stricmp(arg2, instance->imagePath) )
                    {
                        sgfx_LoadImage_5017BC(0, instance, arg1, arg2, 2 - (arg3 != 0));
                    }
                    instance->drawn = 0;
                    break;
                case 2:
                    instance->brightness = p1;
                    instance->contrast = p2;
                    sgfx_Refresh_4FF910(instance);
                    break;
                case 3:
                    if ( instance->animFrame != p1 )
                    {
                        instance->animFrame = p1;
                        instance->drawn = 0;
                    }
                    break;
                case 4:
                    if ( instance->imageBankHandle )
                        insane_ImageBank_708620->Close_55187C((struct imagebank_handle **)&instance->imageBankHandle);
                    instance->drawn = 0;
                    break;
                case 5:
                    instance->alphaEnd = p1;
                    instance->drawn = 0;
                    break;
                case 6:
                    oldRenderFlags = instance->renderFlags;
                    if ( (p1 & 1) != 0 )
                        flagsH = instance->renderFlags | 8;
                    else
                        flagsH = instance->renderFlags & 0xFFFFFFF7;
                    instance->renderFlags = flagsH;
                    flagsRot = instance->renderFlags;
                    if ( (p1 & 2) != 0 )
                        flagsRot = (int)(((unsigned)flagsRot & ~0xFFu) | ((unsigned)(flagsRot | 0x10) & 0xFF));
                    else
                        flagsRot = (int)(((unsigned)flagsRot & ~0xFFu) | ((unsigned)(flagsRot & 0xEF) & 0xFF));
                    instance->renderFlags = flagsRot;
                    if ( (p1 & 4) != 0 )
                        flagsV = instance->renderFlags | 0x20;
                    else
                        flagsV = instance->renderFlags & 0xFFFFFFDF;
                    instance->renderFlags = flagsV;
                    if ( oldRenderFlags != instance->renderFlags )
                        sgfx_Refresh_4FF910(instance);
                    break;
                case 7:
                    if ( arg1 )
                    {
                        struct sgfx_instance *src = (struct sgfx_instance *)arg1;   /* the source instance */
                        instance->base.rect.width = src->base.rect.width;
                        instance->base.rect.height = src->base.rect.height;
                        instance->base.quadVerts[0].x = instance->base.rect.x + src->base.quadVerts[0].x - src->base.rect.x;
                        instance->base.quadVerts[1].x = instance->base.rect.x + src->base.quadVerts[1].x - src->base.rect.x;
                        instance->base.quadVerts[2].x = instance->base.rect.x + src->base.quadVerts[2].x - src->base.rect.x;
                        instance->base.quadVerts[3].x = instance->base.rect.x + src->base.quadVerts[3].x - src->base.rect.x;
                        instance->base.quadVerts[0].y = instance->base.rect.y + src->base.quadVerts[0].y - src->base.rect.y;
                        instance->base.quadVerts[1].y = instance->base.rect.y + src->base.quadVerts[1].y - src->base.rect.y;
                        instance->base.quadVerts[2].y = instance->base.rect.y + src->base.quadVerts[2].y - src->base.rect.y;
                        instance->base.quadVerts[3].y = instance->base.rect.y + src->base.quadVerts[3].y - src->base.rect.y;
                        instance->base.borderThickness = src->base.borderThickness;
                        instance->base.borderSpacing = src->base.borderSpacing;
                        instance->base.borderColor = src->base.borderColor;
                        instance->base.foreColor = src->base.foreColor;
                        instance->base.backColor = src->base.backColor;
                        instance->base.startTime = src->base.startTime;
                        instance->base.duration = src->base.duration;
                        instance->base.easeIn = src->base.easeIn;
                        instance->base.easeOut = src->base.easeOut;
                        instance->base.activateSound = src->base.activateSound;
                        instance->base.rolloverSound = src->base.rolloverSound;
                        instance->base.unrolloverSound = src->base.unrolloverSound;
                        instance->cropLeft = src->cropLeft;
                        instance->cropTop = src->cropTop;
                        instance->cropWidth = src->cropWidth;
                        instance->cropHeight = src->cropHeight;
                        instance->imageWidth = src->imageWidth;
                        instance->imageHeight = src->imageHeight;
                        strcpy(instance->altImagePath, src->altImagePath);
                        strcpy(instance->imagePath, src->imagePath);
                        instance->animFrame = src->animFrame;
                        instance->pingpongDir = src->pingpongDir;
                        instance->delayCounter = src->delayCounter;
                        instance->lastTime = src->lastTime;
                        instance->timeAccum = src->timeAccum;
                        instance->animMode = src->animMode;
                        instance->animFps = src->animFps;
                        instance->fwdLoopDelay = src->fwdLoopDelay;
                        instance->revLoopDelay = src->revLoopDelay;
                        instance->horizSlide = src->horizSlide;
                        instance->vertSlide = src->vertSlide;
                        instance->alphaStart = src->alphaStart;
                        instance->alphaEnd = src->alphaEnd;
                        instance->brightness = src->brightness;
                        instance->contrast = src->contrast;
                        instance->transparentColor = src->transparentColor;
                        instance->renderFlags = src->renderFlags;
                        sgfx_LoadImage_5017BC(0, instance, instance->altImagePath, instance->imagePath, 0);
                    }
                    instance->drawn = 0;
                    break;
                case 8:
                    instance->cropLeft = p1;
                    instance->cropTop = p2;
                    if ( arg3 > 0 )
                        instance->cropWidth = arg3;
                    if ( arg4 > 0 )
                        instance->cropHeight = arg4;
                    instance->drawn = 0;
                    break;
                default:
                    return 0;
            }
        }
    }
    return 0;
}

int __cdecl sgfx_GetProperty_502D50(struct sgfx_instance *instance, int propId,
                                    int *out1, int *out2, int *out3, int *out4)
{
    switch ( propId )
    {
        case 1:
            if ( out1 )
                *out1 = (int)(intptr_t)instance->altImagePath;
            if ( out2 )
                *out2 = (int)(intptr_t)instance->imagePath;
            break;
        case 2:
            if ( out1 )
                *out1 = instance->brightness;
            if ( out2 )
                *out2 = instance->contrast;
            break;
        case 3:
            if ( out1 )
                *out1 = instance->animFrame;
            if ( out2 )
                *out2 = instance->totalFrames;
            break;
        case 5:
            if ( out1 )
                *out1 = instance->alphaEnd;
            break;
        case 6:
            if ( out1 )
                *out1 = ((instance->renderFlags & 0x20) != 0 ? 4 : 0)
                      | ((instance->renderFlags & 0x10) != 0 ? 2 : 0)
                      | ((instance->renderFlags & 8) != 0);
            break;
        case 8:
            if ( out1 )
                *out1 = instance->cropLeft;
            if ( out2 )
                *out2 = instance->cropTop;
            if ( out3 )
                *out3 = instance->cropWidth;
            if ( out4 )
                *out4 = instance->cropHeight;
            break;
        default:
            return 0;
    }
    return 0;
}
