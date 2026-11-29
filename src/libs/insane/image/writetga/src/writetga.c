/**
 * @file writetga.c
 * @brief WRITETGA module (WRITEANIM=insane_tga) -- the Truevision Targa
 *        (.TGA) frame writer.
 *
 * See writetga.h for the file layout. Frame 0 is written to the file opened
 * by @c Open; every later frame goes to the next numerically sequenced name
 * through @c OpenWriteClose.
 *
 * The original WriteFrame / OpenWriteClose are @c __usercall with a value in
 * EBX. EBX is never read; it only passes through to the blit kernels, so the
 * port passes 0 to bitmap_Blit_533267 and keeps a plain @c __cdecl ABI.
 *
 * Namespace prefix: writetga_
 * Original source file: Writtga.c (F:\\btm\\INSANE\\source\\image\\Writtga.c)
 */

#include "writetga/writetga.h"

#include "img/img.h"         /* img_NextSequencedName_53CF6F */

#include <stdint.h>
#include <string.h>          /* memset, strcpy, strlen, _stricmp */

/* ------------------------------------------------------------------ */
/*  String-literal constants (Writtga.c .rdata).                        */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_WRITETGA_635D0C[] = "LECMODULE=insane_writetga";
static char WRITEANIM_INSANE_TGA_635D28[]      = "WRITEANIM=insane_tga";
static char WRITEANIM_INSANE_TGA_635D40[]      = "WRITEANIM=insane_tga";
static char LECMODULE_INSANE_WRITETGA_635D58[] = "LECMODULE=insane_writetga";

static char BITMAP_WORKSPACE_635D74[] = "BITMAP.workspace";
static char MEMORY_WORKSPACE_635D88[] = "MEMORY.workspace";
static char FILE_IO_635D9C[]          = "FILE.io";

static const char WRITE_TGA_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_635DA4[] =
    "WriteTga Module: Cannot allocate bitmap services.";
static const char WRITE_TGA_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_635DD8[] =
    "WriteTga Module: Cannot allocate memory services.";
static const char WRITE_TGA_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_635E0C[] =
    "WriteTga Module: Cannot allocate file services.";

static char TARGA_635E3C[]                  = "Targa";
static char WRITES_TARGA_TGA_FILES_635E44[] = "Writes Targa (.TGA) files.";
static char THIS_MODULE_WRITES_TGA_FILES_635E60[] =
    "This module writes 8,16,24, and 32-bit Tga files. Multiple frames "
    "will be saved as numerically-sequenced files, provided the selected "
    "filename ends in a number (before extension).";
static char TGA_EXTENSION_635F14[] = ".TGA";
static char TGA_EXTENSION_635F1C[] = ".tga";

static const char WRITTGA_C_635F24[] = "F:\\btm\\INSANE\\source\\image\\Writtga.c";
static char       WB_635F4C[]        = "wb";
static const char IMG_WRITETGA_OPEN_CANNOT_OPEN_FILE_S_635F50[] =
    "img_writetga_Open: Cannot open file %s";
static const char WRITTGA_C_635F78[] = "F:\\btm\\INSANE\\source\\image\\Writtga.c";
static const char IMG_WRITETGA_OPEN_CANNOT_ALLOC_WORK_BUFFER_635FA0[] =
    "img_writetga_Open: Cannot alloc work buffer";
static const char WRITTGA_C_635FCC[] = "F:\\btm\\INSANE\\source\\image\\Writtga.c";
static const char WRITE_TGA_MODULE_CANT_INCREMENT_FILENAME_EXPECTING_NAMEXXX_EXT_635FF4[] =
    "WriteTga Module: Can't increment filename (expecting NAMExxx.EXT)";

/* ------------------------------------------------------------------ */
/*  Module globals.                                                     */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable *writetga_MemoryService_6C529C;
struct stdfile_file_vtable   *writetga_FileService_6C52A0;
struct insane_bitmap_vtable  *writetga_BitmapService_6C52A4;
struct lec_share             *writetga_Share_6C52A8;
void                         *writetga_Config_6C52AC;

/* Empty string returned by GetInfo for unknown queries (.bss @ 0x6C52B0). */
static char writetga_EmptyString_6C52B0[4];

/* ------------------------------------------------------------------ */
/*  Registered vtables.                                                 */
/* ------------------------------------------------------------------ */

struct lec_module_vtable writetga_ModuleVtable_635CD8 =
{
    &writetga_Init_536070,
    &writetga_Shutdown_5360B1,
    &writetga_Startup_5360D7,
    (void (__cdecl *)(void))&writetga_Cleanup_53618F
};

/* The slot types use opaque handles; each implementation keeps its own
   typed signature and is cast to the slot type. */
struct insane_writeanim_vtable writetga_WriteanimVtable_635CE8 =
{
    &writetga_GetInfo_5361CB,
    (int  (__cdecl *)(void **, char *))&writetga_Open_5362CD,
    (void (__cdecl *)(void **))&writetga_Close_5363C4,
    (int  (__cdecl *)(void *, int, int, int))&writetga_sub_53642A,
    (int  (__cdecl *)(void *, struct insane_bitmap *, hal_color_rgba *))&writetga_WriteFrame_53643A,
    &writetga_OpenWriteClose_5367C4,
    &writetga_CanWrite_53628B,
    (int  (__cdecl *)(void *, int, int, int, int, int))&writetga_sub_536812,
    (int  (__cdecl *)(void *, int, int, int, int, int))&writetga_sub_53681A
};

/* ------------------------------------------------------------------ */
/*  Lifecycle                                                           */
/* ------------------------------------------------------------------ */

int __cdecl writetga_Init_536070(struct lec_share *share, void *param)
{
    writetga_Share_6C52A8 = share;
    writetga_Config_6C52AC = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_WRITETGA_635D0C, &writetga_ModuleVtable_635CD8);
    writetga_Share_6C52A8->RegisterService_50BB16(WRITEANIM_INSANE_TGA_635D28, &writetga_WriteanimVtable_635CE8);
    return 0;
}

int __cdecl writetga_Shutdown_5360B1(void)
{
    writetga_Share_6C52A8->UnregisterService_50BBDE(WRITEANIM_INSANE_TGA_635D40);
    return writetga_Share_6C52A8->UnregisterService_50BBDE(LECMODULE_INSANE_WRITETGA_635D58);
}

int __cdecl writetga_Startup_5360D7(void)
{
    writetga_BitmapService_6C52A4 = (struct insane_bitmap_vtable *)
        writetga_Share_6C52A8->GetService_50BC78(BITMAP_WORKSPACE_635D74, writetga_Config_6C52AC);
    writetga_MemoryService_6C529C = (struct memory_buffers_vtable *)
        writetga_Share_6C52A8->GetService_50BC78(MEMORY_WORKSPACE_635D88, writetga_Config_6C52AC);
    writetga_FileService_6C52A0 = (struct stdfile_file_vtable *)
        writetga_Share_6C52A8->GetService_50BC78(FILE_IO_635D9C, writetga_Config_6C52AC);
    if (writetga_BitmapService_6C52A4)
    {
        if (writetga_MemoryService_6C529C)
        {
            if (writetga_FileService_6C52A0)
            {
                return 0;
            }
            else
            {
                writetga_Share_6C52A8->Printf_50C66C(WRITE_TGA_MODULE_CANNOT_ALLOCATE_FILE_SERVICES_635E0C);
                return -1;
            }
        }
        else
        {
            writetga_Share_6C52A8->Printf_50C66C(WRITE_TGA_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_635DD8);
            return -1;
        }
    }
    else
    {
        writetga_Share_6C52A8->Printf_50C66C(WRITE_TGA_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_635DA4);
        return -1;
    }
}

int __cdecl writetga_Cleanup_53618F(void)
{
    writetga_Share_6C52A8->ReleaseService_50BDBD(writetga_BitmapService_6C52A4);
    writetga_Share_6C52A8->ReleaseService_50BDBD(writetga_MemoryService_6C529C);
    return writetga_Share_6C52A8->ReleaseService_50BDBD(writetga_FileService_6C52A0);
}

/* ------------------------------------------------------------------ */
/*  WRITEANIM slots                                                     */
/* ------------------------------------------------------------------ */

char *__cdecl writetga_GetInfo_5361CB(int query)
{
    char *result;

    switch (query)
    {
        case 0:
            result = TARGA_635E3C;
            break;
        case 1:
            result = WRITES_TARGA_TGA_FILES_635E44;
            break;
        case 2:
            result = THIS_MODULE_WRITES_TGA_FILES_635E60;
            break;
        case 100:
            result = TGA_EXTENSION_635F14;
            break;
        default:
            result = writetga_EmptyString_6C52B0;
            break;
    }
    return result;
}

int __cdecl writetga_CanWrite_53628B(char *filename)
{
    int len;

    len = (int)strlen(filename);
    return len > 4 && !_stricmp(&filename[len - 4], TGA_EXTENSION_635F1C);
}

int __cdecl writetga_Open_5362CD(struct writetga_handle **outHandle, char *filename)
{
    int status;
    struct writetga_handle *handle;

    handle = (struct writetga_handle *)writetga_MemoryService_6C529C->Alloc_55032D(430, WRITTGA_C_635F24, 208);
    status = (handle != NULL) - 1;
    if (handle != NULL)
    {
        handle->fileHandle = writetga_FileService_6C52A0->Open_51D360(filename, WB_635F4C);
        if (handle->fileHandle)
        {
            memset(handle, 0, 18);
            handle->frameIndex = 0;
            strcpy(handle->filename, filename);
            *outHandle = handle;
            return 0;
        }
        writetga_Share_6C52A8->Printf_50C66C(IMG_WRITETGA_OPEN_CANNOT_OPEN_FILE_S_635F50, filename);
        status = -104;
        if (handle)
            writetga_MemoryService_6C529C->Free_550477(handle, WRITTGA_C_635F78, 224);
    }
    else
    {
        writetga_Share_6C52A8->Printf_50C66C(IMG_WRITETGA_OPEN_CANNOT_ALLOC_WORK_BUFFER_635FA0);
    }
    return status;
}

void __cdecl writetga_Close_5363C4(struct writetga_handle **handlePtr)
{
    if (handlePtr && *handlePtr)
    {
        if ((*handlePtr)->fileHandle)
            writetga_FileService_6C52A0->Close_51D378((*handlePtr)->fileHandle);
        if (*handlePtr)
            writetga_MemoryService_6C529C->Free_550477(*handlePtr, WRITTGA_C_635FCC, 248);
        *handlePtr = NULL;
    }
}

int __cdecl writetga_sub_53642A(struct writetga_handle *handle)
{
    (void)handle;
    return 0;
}

int __cdecl writetga_WriteFrame_53643A(struct writetga_handle *handle, struct insane_bitmap *bitmap,
                                       struct hal_color_rgba *palette)
{
    int frameIndex;
    int bitsPerPixel;
    struct insane_bitmap *dstBitmap;
    int i;
    struct writetga_handle *h;

    h = handle;
    if (!bitmap)
        return -1;
    frameIndex = h->frameIndex;
    h->frameIndex = frameIndex + 1;
    if (frameIndex)
    {
        if (img_NextSequencedName_53CF6F(h->nextFilename, h->filename, h->frameIndex - 1))
        {
            writetga_Share_6C52A8->Printf_50C66C(WRITE_TGA_MODULE_CANT_INCREMENT_FILENAME_EXPECTING_NAMEXXX_EXT_635FF4);
            return -1;
        }
        else
        {
            strcpy(h->filename, h->nextFilename);
            return writetga_OpenWriteClose_5367C4(bitmap, palette, h->nextFilename);
        }
    }
    else
    {
        if (palette)
        {
            h->header.colorMapType = 1;
            h->header.colorMapLength = 256;
            h->header.colorMapEntrySize = 32;
        }
        /* Redundant: bitmap was already tested above. */
        if (bitmap)
        {
            switch ((unsigned int)bitmap->colorModel)
            {
                case 0:
                    h->header.imageType = 1;
                    break;
                case 7:
                case 8:
                    h->header.imageType = 3;
                    break;
                default:
                    h->header.imageType = 2;
                    break;
            }
            h->header.width = (uint16_t)bitmap->width;
            h->header.height = (uint16_t)bitmap->height;
            if ((unsigned int)bitmap->bytesPerPixel < 4u)
                bitsPerPixel = (unsigned int)bitmap->bytesPerPixel < 2u ? 8 : 24;
            else
                bitsPerPixel = 32;
            h->header.bitsPerPixel = (uint8_t)bitsPerPixel;
        }
        /* Identity copies of the 16-bit header words (a byte-order macro that
           is a no-op on little-endian x86). */
        h->header.colorMapOrigin = h->header.colorMapOrigin;
        h->header.colorMapLength = h->header.colorMapLength;
        h->header.xOrigin = h->header.xOrigin;
        h->header.yOrigin = h->header.yOrigin;
        h->header.width = h->header.width;
        h->header.height = h->header.height;
        writetga_FileService_6C52A0->Write_51D3A9(h->fileHandle, &h->header, 18u);
        /* palette NULL crashes here: the loop has no NULL test. */
        for (i = 0; i < 256; ++i)
        {
            writetga_FileService_6C52A0->PutChar_51D5AD(h->fileHandle, (unsigned char)(((uint32_t *)palette)[i] >> 16));
            writetga_FileService_6C52A0->PutChar_51D5AD(h->fileHandle, (unsigned char)(((uint32_t *)palette)[i] >> 8));
            writetga_FileService_6C52A0->PutChar_51D5AD(h->fileHandle, (unsigned char)(((uint32_t *)palette)[i]));
            writetga_FileService_6C52A0->PutChar_51D5AD(h->fileHandle, (unsigned char)(((uint32_t *)palette)[i] >> 24));
        }
        dstBitmap = NULL;
        switch (bitmap->bytesPerPixel)
        {
            case 1:
                writetga_BitmapService_6C52A4->Create_50D2C7(&dstBitmap, bitmap->width, bitmap->height,
                                                             BITMAP_FMT_PAL8);
                break;
            case 2:
            case 3:
                /* 16-bit input is converted to 24-bit RGB. */
                writetga_BitmapService_6C52A4->Create_50D2C7(&dstBitmap, bitmap->width, bitmap->height,
                                                             BITMAP_FMT_RGB888);
                break;
            case 4:
                writetga_BitmapService_6C52A4->Create_50D2C7(&dstBitmap, bitmap->width, bitmap->height,
                                                             BITMAP_FMT_ARGB8888);
                break;
            default:
                /* Unsupported depth: header and colour map are already
                   written; the file is left at 18 + 1024 bytes. */
                break;
        }
        if (dstBitmap)
        {
            bitmap_Blit_533267(dstBitmap, NULL, 0, 0, bitmap, 0);
            writetga_FileService_6C52A0->Write_51D3A9(h->fileHandle, dstBitmap->pixels,
                                                      (unsigned int)(dstBitmap->height * dstBitmap->stride));
            writetga_BitmapService_6C52A4->Free_50DAE8(&dstBitmap);
            return 0;
        }
        else
        {
            return -1;
        }
    }
}

int __cdecl writetga_OpenWriteClose_5367C4(struct insane_bitmap *bitmap, struct hal_color_rgba *palette,
                                           char *filename)
{
    struct writetga_handle *handle;
    int status;

    status = writetga_Open_5362CD(&handle, filename);
    if (!status)
    {
        status = writetga_WriteFrame_53643A(handle, bitmap, palette);
        writetga_Close_5363C4(&handle);
    }
    return status;
}

int __cdecl writetga_sub_536812(void)
{
    return -1;
}

int __cdecl writetga_sub_53681A(void)
{
    return -1;
}
