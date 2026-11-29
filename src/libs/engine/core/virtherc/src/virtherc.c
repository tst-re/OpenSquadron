/**
 * @file virtherc.c
 * @brief VirtHerc virtual text console (VIRTHERC=insane): registrar,
 *        lifecycle and the 9 console service slots.
 *
 * The console is a (width + 2) x height = 82 x 25 8-bit (PAL8) bitmap holding
 * one character per byte. Each row is a C string: column 80 holds a NUL, so
 * GetRowPtr hands out 80-character rows; column 81 is a spare byte. The
 * cursor is two unsigned globals; every compare against the bitmap size in
 * this module is unsigned.
 *
 * Original source: INSANE VirtHerc module (no source path string in the
 * binary; LECMODULE=insane_virtherc).
 */

#include "virtherc/virtherc.h"

#include <stdarg.h>
#include <stdio.h>    /* vsprintf (the engine's statically linked CRT vsprintf) */
#include <string.h>   /* strlen, memset (the engine's CRT strlen and memset_lib_550B60) */

#include <lecshare/types.h>

#include "insane/bitmap.h"    /* struct insane_bitmap, struct insane_bitmap_vtable, bitmap_* */
#include "insane/memory.h"    /* struct memory_buffers_vtable */
#include "insane/services.h"  /* struct virtherc_vtable */

/* ------------------------------------------------------------------ */
/*  String constants (binary .rdata).                                  */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_VIRTHERC_64591C[] = "LECMODULE=insane_virtherc";
static char VIRTHERC_INSANE_645938[]           = "VIRTHERC=insane";
static char VIRTHERC_INSANE_645948[]           = "VIRTHERC=insane";
static char LECMODULE_INSANE_VIRTHERC_645958[] = "LECMODULE=insane_virtherc";

static const char MEMORY_WORKSPACE_645974[] = "MEMORY.workspace";
static const char BITMAP_STORAGE_645988[]   = "BITMAP.storage";

static const char VIRTHERC_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_645998[] =
    "VirtHerc Module: Cannot allocate memory services.";
static const char VIRTHERC_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_6459CC[] =
    "VirtHerc Module: Cannot allocate bitmap services.";

/* ------------------------------------------------------------------ */
/*  Module globals.                                                    */
/* ------------------------------------------------------------------ */

struct memory_buffers_vtable *virtherc_MemoryService_703100;
struct insane_bitmap_vtable  *virtherc_BitmapService_703104;
struct lec_share             *virtherc_Share_703108;
int                           virtherc_Width_70310C;
int                           virtherc_Height_703110;
struct insane_bitmap         *virtherc_Bitmap_703118;
unsigned int                  virtherc_CursorX_70311C;
unsigned int                  virtherc_CursorY_703120;
char                          virtherc_PrintBuffer_703124[1000];
void                         *virtherc_Config_70350C;

/* ------------------------------------------------------------------ */
/*  Registered vtables.                                                */
/* ------------------------------------------------------------------ */

struct lec_module_vtable virtherc_ModuleVtable_6458E8 =
{
    &virtherc_InitVirthercModule_5B87D0,
    &virtherc_Shutdown_5B8825,
    &virtherc_Startup_5B884B,
    &virtherc_Cleanup_5B8963
};

struct virtherc_vtable virtherc_Vtable_6458F8 =
{
    &virtherc_SetCursor_5B89A6,
    &virtherc_GetCursor_5B8A24,
    &virtherc_PutChar_5B8A4A,
    &virtherc_Printf_5B8A7E,
    &virtherc_PrintNoWrap_5B8B28,
    &virtherc_DrawBox_5B8BE8,
    &virtherc_GetHeight_5B8C13,
    &virtherc_GetWidth_5B8C20,
    &virtherc_GetRowPtr_5B8C30
};

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                         */
/* ------------------------------------------------------------------ */

int __cdecl virtherc_InitVirthercModule_5B87D0(struct lec_share *share, void *param)
{
    virtherc_Share_703108 = share;
    virtherc_Config_70350C = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_VIRTHERC_64591C, &virtherc_ModuleVtable_6458E8);
    virtherc_Share_703108->RegisterService_50BB16(VIRTHERC_INSANE_645938, &virtherc_Vtable_6458F8);
    virtherc_Width_70310C = 80;
    virtherc_Height_703110 = 25;
    return 0;
}

int __cdecl virtherc_Shutdown_5B8825(void)
{
    virtherc_Share_703108->UnregisterService_50BBDE(VIRTHERC_INSANE_645948);
    return virtherc_Share_703108->UnregisterService_50BBDE(LECMODULE_INSANE_VIRTHERC_645958);
}

int __cdecl virtherc_Startup_5B884B(void)
{
    int rc;
    int row;

    virtherc_MemoryService_703100 =
        virtherc_Share_703108->GetService_50BC78(MEMORY_WORKSPACE_645974, virtherc_Config_70350C);
    virtherc_BitmapService_703104 =
        virtherc_Share_703108->GetService_50BC78(BITMAP_STORAGE_645988, virtherc_Config_70350C);

    if (virtherc_MemoryService_703100 == NULL)
    {
        virtherc_Share_703108->Printf_50C66C(VIRTHERC_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_645998);
        return -1;
    }
    if (virtherc_BitmapService_703104 == NULL)
    {
        virtherc_Share_703108->Printf_50C66C(VIRTHERC_MODULE_CANNOT_ALLOCATE_BITMAP_SERVICES_6459CC);
        return -1;
    }

    rc = virtherc_BitmapService_703104->Create_50D2C7(&virtherc_Bitmap_703118,
                                                      virtherc_Width_70310C + 2,
                                                      virtherc_Height_703110,
                                                      BITMAP_FMT_PAL8);
    if (rc == 0)
    {
        bitmap_Fill_52EDE0(virtherc_Bitmap_703118, ' ');
        for (row = 0; row < virtherc_Height_703110; ++row)
        {
            /* NUL terminator at column width - 2 (80) of each row. */
            ((char *)virtherc_Bitmap_703118->pixels)
                [virtherc_Bitmap_703118->width + virtherc_Bitmap_703118->stride * row - 2] = '\0';
        }
        virtherc_CursorX_70311C = 0;
        virtherc_CursorY_703120 = 0;
    }
    return rc;
}

int __cdecl virtherc_Cleanup_5B8963(void)
{
    if (virtherc_Bitmap_703118 != NULL)
        virtherc_BitmapService_703104->Free_50DAE8(&virtherc_Bitmap_703118);
    virtherc_Share_703108->ReleaseService_50BDBD(virtherc_MemoryService_703100);
    return virtherc_Share_703108->ReleaseService_50BDBD(virtherc_BitmapService_703104);
}

/* ------------------------------------------------------------------ */
/*  VIRTHERC service slots.                                            */
/* ------------------------------------------------------------------ */

void __cdecl virtherc_SetCursor_5B89A6(int x, int y)
{
    unsigned int maxX = (unsigned int)(virtherc_Bitmap_703118->width - 3);
    unsigned int maxY = (unsigned int)(virtherc_Bitmap_703118->height - 3);

    if ((unsigned int)x > maxX)
        virtherc_CursorX_70311C = maxX;
    else
        virtherc_CursorX_70311C = (x < 0) ? 0u : (unsigned int)x;

    if ((unsigned int)y > maxY)
        virtherc_CursorY_703120 = maxY;
    else
        virtherc_CursorY_703120 = (y < 0) ? 0u : (unsigned int)y;
}

int __cdecl virtherc_GetCursor_5B8A24(int *outX, int *outY)
{
    if (outX != NULL)
        *outX = (int)virtherc_CursorX_70311C;
    if (outY != NULL)
        *outY = (int)virtherc_CursorY_703120;
    return 0;
}

int __cdecl virtherc_PutChar_5B8A4A(char ch)
{
    ((char *)virtherc_Bitmap_703118->pixels)
        [virtherc_CursorY_703120 * (unsigned int)virtherc_Bitmap_703118->stride + virtherc_CursorX_70311C] = ch;
    virtherc_AdvanceCursor_5B8C4B(0, 1);
    return 0;
}

int __cdecl virtherc_Printf_5B8A7E(char *format, ...)
{
    va_list args;
    int     length;
    int     i;

    va_start(args, format);
    vsprintf(virtherc_PrintBuffer_703124, format, args);
    va_end(args);

    length = (int)strlen(virtherc_PrintBuffer_703124);
    for (i = 0; i < length; ++i)
    {
        if (virtherc_PrintBuffer_703124[i] == '\n')
        {
            virtherc_AdvanceCursor_5B8C4B(1, 1);
        }
        else
        {
            ((char *)virtherc_Bitmap_703118->pixels)
                [virtherc_CursorY_703120 * (unsigned int)virtherc_Bitmap_703118->stride + virtherc_CursorX_70311C] =
                virtherc_PrintBuffer_703124[i];
            virtherc_AdvanceCursor_5B8C4B(0, 1);
        }
    }
    return length;
}

int __cdecl virtherc_PrintNoWrap_5B8B28(char *format, ...)
{
    va_list args;
    int     length;
    int     i;

    va_start(args, format);
    vsprintf(virtherc_PrintBuffer_703124, format, args);
    va_end(args);

    length = (int)strlen(virtherc_PrintBuffer_703124);
    for (i = 0; i < length; ++i)
    {
        if (virtherc_PrintBuffer_703124[i] == '\n')
        {
            virtherc_AdvanceCursor_5B8C4B(1, 0);
        }
        else
        {
            ((char *)virtherc_Bitmap_703118->pixels)
                [virtherc_CursorY_703120 * (unsigned int)virtherc_Bitmap_703118->stride + virtherc_CursorX_70311C] =
                virtherc_PrintBuffer_703124[i];
            if (virtherc_CursorX_70311C >= (unsigned int)(virtherc_Bitmap_703118->width - 3))
                return (i & ~0xFF) | (unsigned char)virtherc_PrintBuffer_703124[i];
            virtherc_AdvanceCursor_5B8C4B(0, 0);
        }
    }
    return length;
}

int __cdecl virtherc_DrawBox_5B8BE8(int x, int y, int width, int height, char fillChar)
{
    /* char -> unsigned int converts through the sign-extended value (movsx). */
    return bitmap_FillRect_530830(virtherc_Bitmap_703118, NULL, x, y, width, height, fillChar);
}

int __cdecl virtherc_GetHeight_5B8C13(void)
{
    return virtherc_Bitmap_703118->height;
}

int __cdecl virtherc_GetWidth_5B8C20(void)
{
    return virtherc_Bitmap_703118->width - 2;
}

void *__cdecl virtherc_GetRowPtr_5B8C30(int row)
{
    return (char *)virtherc_Bitmap_703118->pixels + row * virtherc_Bitmap_703118->stride;
}

void __cdecl virtherc_AdvanceCursor_5B8C4B(int newLine, int autoWrap)
{
    if (!newLine)
    {
        ++virtherc_CursorX_70311C;
        if (virtherc_CursorX_70311C < (unsigned int)(virtherc_Bitmap_703118->width - 2))
            return;
        if (!autoWrap)
        {
            --virtherc_CursorX_70311C;
            return;
        }
    }

    virtherc_CursorX_70311C = 0;
    ++virtherc_CursorY_703120;
    if (virtherc_CursorY_703120 < (unsigned int)virtherc_Bitmap_703118->height)
        return;

    --virtherc_CursorY_703120;
    bitmap_BlitUp_52EA80(virtherc_Bitmap_703118, NULL, 0, -1, virtherc_Bitmap_703118, NULL);
    /* memset stands in for the engine's memset_lib_550B60 (same contract). */
    memset((char *)virtherc_Bitmap_703118->pixels
               + (virtherc_Bitmap_703118->height - 1) * virtherc_Bitmap_703118->stride,
           ' ',
           (size_t)(virtherc_Bitmap_703118->width - 2));
}
