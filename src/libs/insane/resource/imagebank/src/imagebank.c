/**
 * @file imagebank.c
 * @brief IMAGEBANK -- cached multi-image bank service (the publisher of
 *        @c insane_ImageBank_708620, consumed by the GRAPHIC SCROBJECT
 *        driver / sgfx). The whole module: lifecycle + the 8-slot service
 *        vtable, the bank-block allocator (Open/Close/Insert/Remove), the
 *        accessors (GetWidth/GetHeight/GetCount), the LRU AcquireBitmap
 *        core, and the two Image.c cache helpers (SaveBack/LoadIntoCache).
 *
 * The original AcquireBitmap and LoadIntoCache take EBX as a register
 * pass-through to bitmap_Fill_52EDE0 (BL/BH scratch only); the port has the
 * cdecl stack signatures and passes 0 for the EBX slot: EBX is never read.
 *
 * Original source file: Image.c (F:\btm\INSANE\source\RESOURCE\Image.c)
 */

#include <string.h>   /* memset, memcpy, memmove (the CRT mem helpers) */

#include "imagebank/imagebank.h"
#include "insane/bitmap.h"     /* bitmap_Fill_52EDE0 */
#include "insane/services.h"   /* struct insane_imagebank_vtable */
#include "pageres/rle.h"       /* rle_Compress_5BACF0, rle_DecodeBytes_550B80 */

/* ------------------------------------------------------------------ */
/*  String-literal constants (Image.c .rdata).                          */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_IMAGEBANK_639648[] = "LECMODULE=insane_imagebank";
static char IMAGEBANK_INSANE_639664[]           = "IMAGEBANK=insane";
static char IMAGEBANK_INSANE_639678[]           = "IMAGEBANK=insane";
static char LECMODULE_INSANE_IMAGEBANK_63968C[] = "LECMODULE=insane_imagebank";
static char BITMAP_STORAGE_6396A8[]             = "BITMAP.storage";
static char MEMORY_WORKSPACE_6396B8[]           = "MEMORY.workspace";

static const char IMAGEBANK_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_6396CC[] =
    "ImageBank Module: Cannot allocate bitmap services.";
static const char IMAGEBANK_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_639700[] =
    "ImageBank Module: Cannot allocate memory services.";

static const char IMAGE_C_639734[] = "F:\\btm\\INSANE\\source\\RESOURCE\\Image.c";
static const char IMAGE_C_63975C[] = "F:\\btm\\INSANE\\source\\RESOURCE\\Image.c";
static const char IMAGE_C_639784[] = "F:\\btm\\INSANE\\source\\RESOURCE\\Image.c";
static const char IMAGE_C_6397AC[] = "F:\\btm\\INSANE\\source\\RESOURCE\\Image.c";
static const char IMAGE_C_6397D4[] = "F:\\btm\\INSANE\\source\\RESOURCE\\Image.c";
static const char IMAGE_C_6397FC[] = "F:\\btm\\INSANE\\source\\RESOURCE\\Image.c";
static const char IMAGE_C_639824[] = "F:\\btm\\INSANE\\source\\RESOURCE\\Image.c";
static const char IMAGE_C_63984C[] = "F:\\btm\\INSANE\\source\\RESOURCE\\Image.c";
static const char IMAGE_C_639874[] = "F:\\btm\\INSANE\\source\\RESOURCE\\Image.c";
static const char IMAGE_C_63989C[] = "F:\\btm\\INSANE\\source\\RESOURCE\\Image.c";

/* ------------------------------------------------------------------ */
/*  Service vtables + resolved service-slot pointers.                   */
/* ------------------------------------------------------------------ */

struct lec_module_vtable imagebank_ModuleVtable_639618 = {
    &imagebank_InitImagebankModule_5515D0,
    &imagebank_Shutdown_551611,
    &imagebank_Startup_551637,
    &imagebank_Cleanup_5516B4,
};

struct insane_imagebank_vtable imagebank_ImagebankVtable_639628 = {
    &imagebank_Open_5516DD,
    &imagebank_Close_55187C,
    &imagebank_InsertImages_551992,
    &imagebank_RemoveImages_551B84,
    &imagebank_GetWidth_551DD8,
    &imagebank_GetHeight_551DF5,
    &imagebank_GetCount_551E13,
    &imagebank_AcquireBitmap_551E27,
};

struct memory_buffers_vtable *imagebank_MemoryService_6CF650;
struct insane_bitmap_vtable  *imagebank_BitmapService_6CF654;
struct lec_share             *imagebank_Share_6CF658;
void                         *imagebank_Config_6CF65C;

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                           */
/* ------------------------------------------------------------------ */

int __cdecl imagebank_InitImagebankModule_5515D0(struct lec_share *share, void *param)
{
    imagebank_Share_6CF658 = share;
    imagebank_Config_6CF65C = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_IMAGEBANK_639648, &imagebank_ModuleVtable_639618);
    imagebank_Share_6CF658->RegisterService_50BB16(IMAGEBANK_INSANE_639664, &imagebank_ImagebankVtable_639628);
    return 0;
}

int __cdecl imagebank_Shutdown_551611(void)
{
    imagebank_Share_6CF658->UnregisterService_50BBDE(IMAGEBANK_INSANE_639678);
    return imagebank_Share_6CF658->UnregisterService_50BBDE(LECMODULE_INSANE_IMAGEBANK_63968C);
}

int __cdecl imagebank_Startup_551637(void)
{
    imagebank_BitmapService_6CF654 =
        (struct insane_bitmap_vtable *)imagebank_Share_6CF658->GetService_50BC78(BITMAP_STORAGE_6396A8, imagebank_Config_6CF65C);
    imagebank_MemoryService_6CF650 =
        (struct memory_buffers_vtable *)imagebank_Share_6CF658->GetService_50BC78(MEMORY_WORKSPACE_6396B8, imagebank_Config_6CF65C);
    if (imagebank_BitmapService_6CF654)
    {
        if (imagebank_MemoryService_6CF650)
        {
            return 0;
        }
        else
        {
            imagebank_Share_6CF658->Printf_50C66C(IMAGEBANK_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_639700);
            return -1;
        }
    }
    else
    {
        imagebank_Share_6CF658->Printf_50C66C(IMAGEBANK_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_6396CC);
        return -1;
    }
}

void __cdecl imagebank_Cleanup_5516B4(void)
{
    imagebank_Share_6CF658->ReleaseService_50BDBD(imagebank_BitmapService_6CF654);
    imagebank_Share_6CF658->ReleaseService_50BDBD(imagebank_MemoryService_6CF650);
}

/* ------------------------------------------------------------------ */
/*  Bank block management                                               */
/* ------------------------------------------------------------------ */

int __cdecl imagebank_Open_5516DD(
        struct imagebank_handle **outHandle,
        int defaultWidth,
        int defaultHeight,
        int imageCount,
        int cacheSlots,
        int pixelFormat,
        int flags)
{
    int i;
    int j;
    struct imagebank_handle *bank;

    if ((flags & 1) != 0 && cacheSlots < imageCount)
        cacheSlots = imageCount;
    bank = (struct imagebank_handle *)imagebank_MemoryService_6CF650->Alloc_55032D(
               20 * (imageCount + 10) + 16 * cacheSlots + 36, IMAGE_C_639734, 212);
    if (bank == 0)
        return -101;
    /* block = 36-byte header area (32 bytes used, cache starts at +32: 4 bytes slack) + 16*cacheSlots
       + 20*(imageCount+10) -- original behaviour, kept */
    memset(bank, 0, (size_t)(20 * (imageCount + 10) + 16 * cacheSlots + 36));
    bank->capacity = imageCount + 10;
    bank->imageCount = imageCount;
    bank->cacheSize = cacheSlots;
    bank->pixelFormat = pixelFormat;
    bank->cache = (struct imagebank_cache_slot *)&bank[1];
    bank->images = (struct imagebank_image *)&bank->cache[cacheSlots];
    bank->flags = flags;
    for (i = 0; i < imageCount; ++i)
    {
        bank->images[i].width = defaultWidth;
        bank->images[i].height = defaultHeight;
        bank->images[i].storageFormat = 0;
        bank->images[i].rawData = 0;
    }
    for (j = 0; j < cacheSlots; ++j)
    {
        bank->cache[j].flags = 0;
        bank->cache[j].imageIndex = -1;
        bank->cache[j].bitmap = 0;
    }
    *outHandle = bank;
    return 0;
}

void __cdecl imagebank_Close_55187C(struct imagebank_handle **handlePtr)
{
    int i;
    int j;
    struct imagebank_handle *bank;

    bank = *handlePtr;
    if (*handlePtr)
    {
        for (i = 0; i < bank->imageCount; ++i)
        {
            if (bank->images[i].rawData)
            {
                imagebank_MemoryService_6CF650->Free_550477(bank->images[i].rawData, IMAGE_C_63975C, 267);
                bank->images[i].rawData = 0;
            }
        }
        for (j = 0; j < bank->cacheSize; ++j)
        {
            if (bank->cache[j].bitmap)
                imagebank_BitmapService_6CF654->Free_50DAE8(&bank->cache[j].bitmap);
        }
        if (bank)
            imagebank_MemoryService_6CF650->Free_550477(bank, IMAGE_C_639784, 278);
        *handlePtr = 0;
    }
}

int __cdecl imagebank_InsertImages_551992(
        struct imagebank_handle **handlePtr,
        int insertIndex,
        int count,
        int width,
        int height)
{
    int i;
    int j;
    struct imagebank_handle *bank;

    bank = *handlePtr;
    if (count + (*handlePtr)->imageCount > (*handlePtr)->capacity)
    {
        bank = (struct imagebank_handle *)imagebank_MemoryService_6CF650->Realloc_5505F7(
                   bank,
                   20 * (bank->imageCount + count + 10) + 16 * bank->cacheSize + 36,
                   IMAGE_C_6397AC,
                   300);
        if (bank == 0)
            return (bank != 0) - 1;
        bank->capacity = bank->imageCount + count + 10;
        bank->cache = (struct imagebank_cache_slot *)&bank[1];
        bank->images = (struct imagebank_image *)&bank->cache[bank->cacheSize];
        *handlePtr = bank;
    }
    /* the CRT memcpy (crt_lib_memcpy_0_5A2850) is overlap-safe; source and destination overlap here */
    memmove(
        &bank->images[count + insertIndex],
        &bank->images[insertIndex],
        (size_t)(20 * (bank->imageCount - insertIndex)));
    memset(&bank->images[insertIndex], 0, (size_t)(20 * count));
    bank->imageCount += count;
    for (i = 0; i < count; ++i)
    {
        bank->images[i + insertIndex].rawData = 0;
        bank->images[i + insertIndex].width = width;
        bank->images[i + insertIndex].height = height;
        bank->images[i + insertIndex].storageFormat = 0;
    }
    for (j = 0; j < bank->cacheSize; ++j)
    {
        if (bank->cache[j].imageIndex >= insertIndex)
            bank->cache[j].imageIndex += count;
    }
    return 0;
}

int __cdecl imagebank_RemoveImages_551B84(struct imagebank_handle **handlePtr, int removeIndex, int count)
{
    int i;
    int j;
    struct imagebank_handle *bank;

    bank = *handlePtr;
    if (count + removeIndex > (*handlePtr)->imageCount)
        count = bank->imageCount - removeIndex;
    if (count > 0)
    {
        if (bank->imageCount - count < bank->capacity - 20)
        {
            for (i = 0; i < count; ++i)
            {
                /* rawData of removed entries is freed only on this shrink path; otherwise it leaks -- original behaviour, kept */
                if (bank->images[i + removeIndex].rawData)
                {
                    imagebank_MemoryService_6CF650->Free_550477(bank->images[i + removeIndex].rawData, IMAGE_C_6397D4, 355);
                    bank->images[i + removeIndex].rawData = 0;
                }
            }
            /* the block shrinks to imageCount-count+10 entries before the move below; with count >= 11 the move
               reads past the new block -- original behaviour, kept */
            bank = (struct imagebank_handle *)imagebank_MemoryService_6CF650->Realloc_5505F7(
                       bank,
                       20 * (bank->imageCount - count + 10) + 16 * bank->cacheSize + 36,
                       IMAGE_C_6397FC,
                       360);
            if (bank == 0)
                return (bank != 0) - 1;
            bank->capacity = bank->imageCount - count + 10;
            bank->cache = (struct imagebank_cache_slot *)&bank[1];
            bank->images = (struct imagebank_image *)&bank->cache[bank->cacheSize];
            *handlePtr = bank;
        }
        /* the CRT memcpy (crt_lib_memcpy_0_5A2850) is overlap-safe; source and destination overlap here */
        memmove(
            &bank->images[removeIndex],
            &bank->images[count + removeIndex],
            (size_t)(20 * (bank->imageCount - removeIndex - count)));
        bank->imageCount -= count;
    }
    for (j = 0; j < bank->cacheSize; ++j)
    {
        if (bank->cache[j].imageIndex >= removeIndex)
        {
            if (bank->cache[j].imageIndex < count + removeIndex)
            {
                /* the invalidated slot keeps its bitmap; only flags and imageIndex are reset -- original behaviour, kept */
                bank->cache[j].flags = 0;
                bank->cache[j].imageIndex = -1;
            }
            else
            {
                bank->cache[j].imageIndex -= count;
            }
        }
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Accessors                                                           */
/* ------------------------------------------------------------------ */

int __cdecl imagebank_GetWidth_551DD8(struct imagebank_handle *handle, int index)
{
    return handle->images[index].width;
}

int __cdecl imagebank_GetHeight_551DF5(struct imagebank_handle *handle, int index)
{
    return handle->images[index].height;
}

int __cdecl imagebank_GetCount_551E13(struct imagebank_handle *handle)
{
    return handle->imageCount;
}

/* ------------------------------------------------------------------ */
/*  AcquireBitmap -- the core LRU acquire/decode path.                  */
/* ------------------------------------------------------------------ */

struct insane_bitmap *__cdecl imagebank_AcquireBitmap_551E27(struct imagebank_handle *handle,
                                                             int imageIndex, int flags)
{
    int slotFlags;
    int victim;
    int i;
    int j;
    int k;

    for (i = 0; i < handle->cacheSize; ++i)
        ++handle->cache[i].age;
    for (j = 0;; ++j)
    {
        if (j >= handle->cacheSize)
        {
            /* LRU victim = slot with the highest age; slot 0 is used even when cacheSize is 0 -- original behaviour, kept */
            victim = 0;
            for (k = 1; k < handle->cacheSize; ++k)
            {
                if (handle->cache[k].age > handle->cache[victim].age)
                    victim = k;
            }
            if (handle->cache[victim].bitmap
                && (handle->cache[victim].flags & 2) != 0
                && image_SaveBack_552204(
                       &handle->cache[victim],
                       &handle->images[handle->cache[victim].imageIndex],
                       handle->flags))
            {
                return 0;
            }
            if (handle->cache[victim].bitmap
                && (handle->cache[victim].bitmap->width != handle->images[imageIndex].width
                    || handle->cache[victim].bitmap->height != handle->images[imageIndex].height))
            {
                imagebank_BitmapService_6CF654->Free_50DAE8(&handle->cache[victim].bitmap);
            }
            if (!handle->cache[victim].bitmap
                && imagebank_BitmapService_6CF654->Create_50D2C7(
                       &handle->cache[victim].bitmap,
                       handle->images[imageIndex].width,
                       handle->images[imageIndex].height,
                       (enum bitmap_pixel_format)handle->pixelFormat))
            {
                return 0;
            }
            if ((flags & 1) != 0)
                image_LoadIntoCache_552380(&handle->cache[victim], &handle->images[imageIndex]);
            handle->cache[victim].imageIndex = imageIndex;
            handle->cache[victim].age = 0;
            handle->cache[victim].flags = flags & 6;
            return handle->cache[victim].bitmap;
        }
        if (imageIndex == handle->cache[j].imageIndex && handle->cache[j].bitmap)
            break;
    }
    if ((handle->cache[j].flags & 4) != 0)
    {
        if ((handle->cache[j].flags & 2) != 0 && (flags & 4) == 0)
        {
            if (image_SaveBack_552204(&handle->cache[j], &handle->images[handle->cache[j].imageIndex], handle->flags))
                return 0;
            /* clear the dirty bit in the low byte only (and al, 0FDh) after the save-back */
            slotFlags = handle->cache[j].flags;
            slotFlags = (slotFlags & ~0xFF) | (slotFlags & 0xFD);
            handle->cache[j].flags = slotFlags;
        }
    }
    else if ((flags & 1) != 0)
    {
        image_LoadIntoCache_552380(&handle->cache[j], &handle->images[imageIndex]);
    }
    handle->cache[j].age = 0;
    handle->cache[j].flags = (handle->cache[j].flags & 2) | (flags & 6);
    return handle->cache[j].bitmap;
}

/* ------------------------------------------------------------------ */
/*  Image.c cache helpers.                                              */
/* ------------------------------------------------------------------ */

int __cdecl image_SaveBack_552204(struct imagebank_cache_slot *cacheSlot,
                                  struct imagebank_image *imageEntry, int handleFlags)
{
    int srcSize;

    srcSize = cacheSlot->bitmap->height * cacheSlot->bitmap->stride;
    if (imageEntry->rawData)
    {
        imagebank_MemoryService_6CF650->Free_550477(imageEntry->rawData, IMAGE_C_639824, 536);
        imageEntry->rawData = 0;
    }
    if ((handleFlags & 1) != 0)
    {
        imageEntry->rawData = imagebank_MemoryService_6CF650->Alloc_55032D(srcSize, IMAGE_C_63984C, 545);
        if (imageEntry->rawData == 0)
            return -1;
        memcpy(imageEntry->rawData, cacheSlot->bitmap->pixels, (size_t)srcSize);
        imageEntry->dataSize = srcSize;
        imageEntry->storageFormat = 3;
    }
    else
    {
        imageEntry->rawData = imagebank_MemoryService_6CF650->Alloc_55032D(srcSize + 100, IMAGE_C_639874, 557);
        if (imageEntry->rawData == 0)
            return -1;
        imageEntry->dataSize = rle_Compress_5BACF0((unsigned char *)imageEntry->rawData,
                                                   (char *)cacheSlot->bitmap->pixels, srcSize, srcSize);
        /* dataSize 0 (compression did not shrink the data): the srcSize+100 block stays in rawData,
           storageFormat keeps its old value and the function returns 0 -- original behaviour, kept */
        if (imageEntry->dataSize)
        {
            imageEntry->storageFormat = 2;
            /* a failed shrinking Realloc leaves rawData NULL and still returns 0 -- original behaviour, kept */
            imageEntry->rawData = imagebank_MemoryService_6CF650->Realloc_5505F7(
                                      imageEntry->rawData,
                                      imageEntry->dataSize,
                                      IMAGE_C_63989C,
                                      567);
            if (imageEntry->rawData != 0)
                return 0;
        }
    }
    return 0;
}

void __cdecl image_LoadIntoCache_552380(struct imagebank_cache_slot *cacheSlot,
                                        struct imagebank_image *imageEntry)
{
    int storageFormat;

    storageFormat = imageEntry->storageFormat;
    if (storageFormat == 2)
    {
        if (imageEntry->rawData)
            rle_DecodeBytes_550B80(
                (unsigned char *)cacheSlot->bitmap->pixels,
                (const unsigned char *)imageEntry->rawData,
                cacheSlot->bitmap->height * cacheSlot->bitmap->stride);
    }
    else if (storageFormat == 3)
    {
        if (imageEntry->rawData)
            memcpy(
                cacheSlot->bitmap->pixels,
                imageEntry->rawData,
                (size_t)(cacheSlot->bitmap->height * cacheSlot->bitmap->stride));
    }
    else
    {
        /* EBX is never read by bitmap_Fill_52EDE0 (BL/BH scratch in its kernel): 0 */
        bitmap_Fill_52EDE0(cacheSlot->bitmap, 0);
    }
}
