/**
 * @file sarr.c
 * @brief SARR -- the ARROW SCROBJECT type driver. The whole driver: the
 *        module-init + the 19-slot vtable, the metadata/lifecycle path
 *        (Query / Create / Destroy / Load / Save), the content path
 *        (Interpolate + Render -- the arrow has no real Refresh) and the
 *        editor (EditProperties + FormCallback + EditAnimation).
 *
 * Original source file: Fett\source\O_arrow.c
 */

#include <stdint.h>  /* intptr_t */
#include <stdio.h>   /* sscanf */
#include <string.h>  /* memset, strcat */

#include "sarr/sarr.h"
#include "lecshare/log.h"     /* lec_LogMessage_550950 */
#include "insane/memory.h"    /* insane_Memory_708658 */
#include "insane/stdfile.h"   /* insane_File_708644 */
#include "insane/services.h"  /* insane_Gui_708640 */
#include "insane/bitmap.h"    /* bitmap_DrawVLine_531D2C / bitmap_DrawHLine_531BEE */
#include "dirtyrect/dirtyrect.h"    /* dirtyrect_AddRectMerge_50309C */

/* ------------------------------------------------------------------ */
/*  String-literal constants (O_arrow.c .rdata).                       */
/* ------------------------------------------------------------------ */

static char       LECMODULE_SWE_ARROW_614FB8[] = "LECMODULE=swe_arrow";
static char       SCROBJECT_ARROW_614FCC[]     = "SCROBJECT=arrow";

static char       SCROBJECT_ARROW_614FDC[] = "SCROBJECT=arrow";   /* writable: UnregisterService strips in place */
static char       LECMODULE_SWE_ARROW_614FEC[] = "LECMODULE=swe_arrow"; /* writable: UnregisterService strips in place */
static const char O_ARROW_C_61506C[]         = "D:\\Scoundrel\\Code\\Fett\\source\\O_arrow.c";

static char ARROW_615004[]  = "Arrow";
static char ARROW_SCREEN_OBJECT_SHORT_DESCRIPTION_61500C[] = "Arrow Screen Object (Short description)";
static char ARROW_SCREEN_OBJECT_LONG_DESCRIPTION_615034[]  = "Arrow Screen Object (Long description)";
static char ARRW_61505C[]   = "ARRW";
static char ARROW_615064[]  = "Arrow";
static const char aA_20[]   = "a";

static const char O_ARROW_C_615094[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_arrow.c";
static const char O_ARROW_C_6150DC[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_arrow.c";
static const char O_ARROW_C_615124[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_arrow.c";

static const char asc_615160[]      = " ";        /* one indent unit (renders empty in export) */
static const char S_ARROW_615164[]  = "%sAROW\n";
static const char _S_LD_D_D_61516C[] = "%s   %ld %d %d\n";
static const char _S_D_D_61517C[]   = "%s   %d %d\n";
static const char _S_0_615188[]     = "%s   0\n";

/* Query default (.bss). */
static char sarr_str_Empty_670190[4];

/* ------------------------------------------------------------------ */
/*  Dropdown item tables (.data char * arrays).                        */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/*  Module globals (O_arrow.c .data / .bss).                           */
/* ------------------------------------------------------------------ */

struct lec_share     *sarr_Share_66EDF0;
void                 *sarr_Config_670184;

static char sarr_LineBuffer_66EDF8[5000];     /* file read-line scratch */

short sarr_DirectionLUT_614D60[12] = { 257, 258, 528, 544, 1601, 1668, 1554, 1576, 2324, 2376, 2337, 2434 };

/* ------------------------------------------------------------------ */
/*  Editor form tables (O_arrow.c .data).                              */
/* ------------------------------------------------------------------ */

struct lec_module_vtable sarr_ModuleVtable_614D00 = {
    &sarr_Init_4FAE40,
    &sarr_Shutdown_4FAE81,
    &sarr_Startup_4FAEA7,
    &sarr_Cleanup_4FAEAE,
};

/* The slots take struct sobj_instance * and the full slot argument list; the
 * driver functions take struct sarr_instance * and only the arguments they
 * read (several take none and return void), so those entries are cast to the
 * slot type (cdecl: the caller pops, extra trailing arguments are harmless). */
struct scrobject_vtable sarr_ObjectVtable_614D10 = {
    &sarr_Query_4FAEB3,
    (int (__cdecl *)(void **))&sarr_Create_4FAF18,
    (int (__cdecl *)(void **))&sarr_Destroy_4FAFBF,
    (int (__cdecl *)(void *, struct sobj_instance *))&sarr_Load_4FB03A,
    (int (__cdecl *)(void *, struct sobj_instance *, int))&sarr_Save_4FB0FD,
    &sarr_ObjCleanup_4FB1D4,
    &sarr_Finalize_4FB1D9,
    (void (__cdecl *)(struct sobj_instance *))&sarr_PostLoad_4FB1DE,
    (int (__cdecl *)(struct sobj_instance *, int))&sarr_Refresh_4FB1E3,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&sarr_Interpolate_4FB1E8,
    (int (__cdecl *)(struct sobj_instance *, struct insane_bitmap *, struct rect_xywh *, int, int))&sarr_Render_4FB2B4,
    (int (__cdecl *)(struct sobj_instance *))&sarr_Modify_4FBCD6,
    (int (__cdecl *)(struct sobj_instance *))&sarr_EditProperties_4FBCDB,
    (int (__cdecl *)(struct sobj_instance *))&sarr_ImportFile_4FBFA2,
    (void (__cdecl *)(struct sobj_instance *))&sarr_Export_4FBFA7,
    (int (__cdecl *)(struct sobj_instance *, int, int *, int *, int, int, int))&sarr_DragOverride_4FBFAC,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&sarr_OnClick_4FBFB3,
    (int (__cdecl *)(struct sobj_instance *, int, char *, char *, int, int))&sarr_SetProperty_4FBFBA,
    (int (__cdecl *)(struct sobj_instance *, int, void *, void *, void *, void *))&sarr_GetProperty_4FBFC1,
};

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl sarr_Init_4FAE40(struct lec_share *share, void *config)
{
    sarr_Share_66EDF0 = share;
    sarr_Config_670184 = config;
    share->RegisterService_50BB16(LECMODULE_SWE_ARROW_614FB8, &sarr_ModuleVtable_614D00);
    sarr_Share_66EDF0->RegisterService_50BB16(SCROBJECT_ARROW_614FCC, &sarr_ObjectVtable_614D10);
    return 0;
}

int __cdecl sarr_Shutdown_4FAE81(void)
{
    sarr_Share_66EDF0->UnregisterService_50BBDE(SCROBJECT_ARROW_614FDC);
    return sarr_Share_66EDF0->UnregisterService_50BBDE(LECMODULE_SWE_ARROW_614FEC);
}

int __cdecl sarr_Startup_4FAEA7(void)
{
    return 0;
}

void __cdecl sarr_Cleanup_4FAEAE(void)
{
}

/* ------------------------------------------------------------------ */
/*  Metadata + instance lifecycle.                                     */
/* ------------------------------------------------------------------ */

char *__cdecl sarr_Query_4FAEB3(int cmd)
{
    char *result;

    switch ( cmd )
    {
        case 0:  result = ARROW_615004; break;
        case 1:  result = ARROW_SCREEN_OBJECT_SHORT_DESCRIPTION_61500C; break;
        case 2:  result = ARROW_SCREEN_OBJECT_LONG_DESCRIPTION_615034; break;
        case 3:  result = ARRW_61505C; break;
        case 4:  result = ARROW_615064; break;
        case 5:  result = (char *)aA_20; break;
        default: result = sarr_str_Empty_670190; break;
    }
    return result;
}

int __cdecl sarr_Create_4FAF18(struct sarr_instance **outInstance)
{
    struct sarr_instance *arrow;

    *outInstance = insane_Memory_708658->Alloc_55032D(508, O_ARROW_C_61506C, 175);
    if ( *outInstance == 0 )
        return (*outInstance != 0) - 1;
    arrow = *outInstance;
    memset(*outInstance, 0, 508);
    arrow->base.foreColor = 0xFFFFFFFFu;
    arrow->base.stateFlags |= SOBJ_STATE_INACTIVE;
    arrow->alphaEnd = 255;
    arrow->alphaStart = 255;
    arrow->headType = 1;
    return 0;
}

int __cdecl sarr_Destroy_4FAFBF(struct sarr_instance **instance)
{
    int result;
    struct sarr_instance *deadRead;

    deadRead = *instance;
    (void)deadRead;
    if ( !instance )
        return lec_LogMessage_550950("%s line %d: Free Null handle.", O_ARROW_C_615094, 202);
    if ( !*instance )
        return lec_LogMessage_550950("%s line %d: Free Null object.", O_ARROW_C_6150DC, 203);
    insane_Memory_708658->Free_550477(*instance, O_ARROW_C_615124, 205);
    result = (int)(intptr_t)instance;
    *instance = 0;
    return result;
}

int __cdecl sarr_Load_4FB03A(void *fileHandle, struct sarr_instance *instance)
{
    insane_File_708644->ReadLine_51D467(fileHandle, sarr_LineBuffer_66EDF8, 79);
    insane_File_708644->ReadLine_51D467(fileHandle, sarr_LineBuffer_66EDF8, 199);
    sscanf(sarr_LineBuffer_66EDF8, "%ld %d %d",
           &instance->animFlags, &instance->headType, &instance->directionIndex);
    insane_File_708644->ReadLine_51D467(fileHandle, sarr_LineBuffer_66EDF8, 79);
    sscanf(sarr_LineBuffer_66EDF8, "%d %d", &instance->alphaStart, &instance->alphaEnd);
    insane_File_708644->ReadLine_51D467(fileHandle, sarr_LineBuffer_66EDF8, 79);
    return 0;
}

int __cdecl sarr_Save_4FB0FD(void *fileHandle, struct sarr_instance *instance, int indentLevel)
{
    int i;
    char indent[80];
    struct sarr_instance *arrow;

    arrow = instance;
    indent[0] = 0;
    for ( i = 0; i < indentLevel; ++i )
        strcat(indent, asc_615160);
    insane_File_708644->Printf_51D50C(fileHandle, (char *)S_ARROW_615164, indent);
    insane_File_708644->Printf_51D50C(fileHandle, (char *)_S_LD_D_D_61516C, indent,
                                      arrow->animFlags, arrow->headType, arrow->directionIndex);
    insane_File_708644->Printf_51D50C(fileHandle, (char *)_S_D_D_61517C, indent,
                                      arrow->alphaStart, arrow->alphaEnd);
    insane_File_708644->Printf_51D50C(fileHandle, (char *)_S_0_615188, indent);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Lifecycle no-ops (empty bodies in the binary).                     */
/* ------------------------------------------------------------------ */

void __cdecl sarr_ObjCleanup_4FB1D4(void)
{
}

void __cdecl sarr_Finalize_4FB1D9(void)
{
}

void __cdecl sarr_PostLoad_4FB1DE(void)
{
}

void __cdecl sarr_Refresh_4FB1E3(void)
{
}

void __cdecl sarr_Modify_4FBCD6(void)
{
}

void __cdecl sarr_ImportFile_4FBFA2(void)
{
}

void __cdecl sarr_Export_4FBFA7(void)
{
}

int __cdecl sarr_DragOverride_4FBFAC(void)
{
    return 0;
}

int __cdecl sarr_OnClick_4FBFB3(void)
{
    return 0;
}

int __cdecl sarr_SetProperty_4FBFBA(void)
{
    return 0;
}

int __cdecl sarr_GetProperty_4FBFC1(void)
{
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Content path.                                                      */
/* ------------------------------------------------------------------ */

int __cdecl sarr_Interpolate_4FB1E8(struct sarr_instance *arrow, int progress, int forceRedraw)
{
    int result;
    short dir;
    int length;

    dir = sarr_DirectionLUT_614D60[arrow->directionIndex];
    length = 0;
    if ( (dir & 0x500) != 0 )
        length = arrow->base.rect.height - 4;
    if ( (dir & 0xA00) != 0 )
        length = length + arrow->base.rect.width - 4;
    if ( (arrow->animFlags & 3) != 0 )
        length = (progress * length) >> 16;
    if ( forceRedraw || !arrow->dirtyFlag || length != arrow->cachedOffset )
        dirtyrect_AddRectMerge_50309C(&arrow->base.rect);
    result = (int)(intptr_t)arrow;
    arrow->dirtyFlag = 1;
    arrow->cachedOffset = length;
    return result;
}

int __cdecl sarr_Render_4FB2B4(struct sarr_instance *arrow,
                               struct insane_bitmap *bitmap)
{
    int result;
    int mirHorizClamp;
    int mirHorizFromVert;
    int mirHorizRaw;
    int mirVertClamp;
    int mirVertFromHoriz;
    int mirVertRaw;
    int headHorizLen;
    int headVertLen;
    int horizClamp;
    int horizFromVert;
    int horizRaw;
    int vertClamp;
    int vertFromHoriz;
    int vertRaw;
    int horizLen;
    short dir;
    int vertLen;

    dir = sarr_DirectionLUT_614D60[arrow->directionIndex];
    if ( (dir & 0x100) != 0 )
    {
        vertRaw = arrow->cachedOffset;
    }
    else
    {
        if ( (dir & 0x400) != 0 )
            vertFromHoriz = arrow->cachedOffset - (arrow->base.rect.width - 4);
        else
            vertFromHoriz = 0;
        vertRaw = vertFromHoriz;
    }
    if ( vertRaw <= arrow->base.rect.height - 4 )
        vertClamp = vertRaw < 0 ? 0 : vertRaw;
    else
        vertClamp = arrow->base.rect.height - 4;
    vertLen = vertClamp;
    if ( (dir & 0x200) != 0 )
    {
        horizRaw = arrow->cachedOffset;
    }
    else
    {
        if ( (dir & 0x800) != 0 )
            horizFromVert = arrow->cachedOffset - (arrow->base.rect.height - 4);
        else
            horizFromVert = 0;
        horizRaw = horizFromVert;
    }
    if ( horizRaw <= arrow->base.rect.width - 4 )
        horizClamp = horizRaw < 0 ? 0 : horizRaw;
    else
        horizClamp = arrow->base.rect.width - 4;
    horizLen = horizClamp;
    if ( arrow->headType )
    {
        if ( (arrow->animFlags & 3) == 2 )
        {
            if ( (dir & 0x500) != 0 && arrow->cachedOffset )
                headVertLen = arrow->base.rect.height - 4;
            else
                headVertLen = 0;
            vertLen = headVertLen;
            if ( (dir & 0xA00) != 0 && arrow->cachedOffset )
                headHorizLen = arrow->base.rect.width - 4;
            else
                headHorizLen = 0;
            horizLen = headHorizLen;
        }
        if ( horizLen && (!vertLen || (dir & 0x800) != 0) )
        {
            if ( (dir & 0x80) != 0 )
            {
                bitmap_DrawVLine_531D2C(bitmap,
                    0,
                    horizLen - (arrow->base.rect.width - 4) + arrow->base.rect.width + arrow->base.rect.x - 5,
                    arrow->base.rect.y + arrow->base.rect.height - 5,
                    5,
                    (int)arrow->base.foreColor);
                bitmap_DrawVLine_531D2C(bitmap,
                    0,
                    horizLen - arrow->base.rect.width + arrow->base.rect.width + arrow->base.rect.x,
                    arrow->base.rect.y + arrow->base.rect.height - 4,
                    3,
                    (int)arrow->base.foreColor);
            }
            if ( (dir & 0x20) != 0 )
            {
                bitmap_DrawVLine_531D2C(bitmap,
                    0,
                    horizLen - (arrow->base.rect.width - 4) + arrow->base.rect.width + arrow->base.rect.x - 5,
                    arrow->base.rect.y,
                    5,
                    (int)arrow->base.foreColor);
                bitmap_DrawVLine_531D2C(bitmap,
                    0,
                    horizLen - arrow->base.rect.width + arrow->base.rect.width + arrow->base.rect.x,
                    arrow->base.rect.y + 1,
                    3,
                    (int)arrow->base.foreColor);
            }
            if ( (dir & 0x40) != 0 )
            {
                bitmap_DrawVLine_531D2C(bitmap,
                    0,
                    arrow->base.rect.x - horizLen + arrow->base.rect.width,
                    arrow->base.rect.y + arrow->base.rect.height - 5,
                    5,
                    (int)arrow->base.foreColor);
                bitmap_DrawVLine_531D2C(bitmap,
                    0,
                    arrow->base.rect.x + 3 - horizLen + arrow->base.rect.width - 4,
                    arrow->base.rect.y + arrow->base.rect.height - 4,
                    3,
                    (int)arrow->base.foreColor);
            }
            if ( (dir & 0x10) != 0 )
            {
                bitmap_DrawVLine_531D2C(bitmap,
                    0,
                    arrow->base.rect.x - horizLen + arrow->base.rect.width,
                    arrow->base.rect.y,
                    5,
                    (int)arrow->base.foreColor);
                bitmap_DrawVLine_531D2C(bitmap,
                    0,
                    arrow->base.rect.x + 3 - horizLen + arrow->base.rect.width - 4,
                    arrow->base.rect.y + 1,
                    3,
                    (int)arrow->base.foreColor);
            }
        }
        if ( vertLen && (!horizLen || (dir & 0x400) != 0) )
        {
            if ( (dir & 1) != 0 )
            {
                bitmap_DrawHLine_531BEE(bitmap,
                    0,
                    arrow->base.rect.x,
                    arrow->base.rect.y - vertLen + arrow->base.rect.height,
                    5,
                    (int)arrow->base.foreColor);
                bitmap_DrawHLine_531BEE(bitmap,
                    0,
                    arrow->base.rect.x + 1,
                    arrow->base.rect.y + 3 - vertLen + arrow->base.rect.height - 4,
                    3,
                    (int)arrow->base.foreColor);
            }
            if ( (dir & 4) != 0 )
            {
                bitmap_DrawHLine_531BEE(bitmap,
                    0,
                    arrow->base.rect.x + arrow->base.rect.width - 5,
                    arrow->base.rect.y - vertLen + arrow->base.rect.height,
                    5,
                    (int)arrow->base.foreColor);
                bitmap_DrawHLine_531BEE(bitmap,
                    0,
                    arrow->base.rect.x + arrow->base.rect.width - 4,
                    arrow->base.rect.y + 3 - vertLen + arrow->base.rect.height - 4,
                    3,
                    (int)arrow->base.foreColor);
            }
            if ( (dir & 2) != 0 )
            {
                bitmap_DrawHLine_531BEE(bitmap,
                    0,
                    arrow->base.rect.x,
                    arrow->base.rect.height + arrow->base.rect.y + vertLen - 5 - (arrow->base.rect.height - 4),
                    5,
                    (int)arrow->base.foreColor);
                bitmap_DrawHLine_531BEE(bitmap,
                    0,
                    arrow->base.rect.x + 1,
                    arrow->base.rect.height + arrow->base.rect.y + vertLen - arrow->base.rect.height,
                    3,
                    (int)arrow->base.foreColor);
            }
            if ( (dir & 8) != 0 )
            {
                bitmap_DrawHLine_531BEE(bitmap,
                    0,
                    arrow->base.rect.x + arrow->base.rect.width - 5,
                    arrow->base.rect.height + arrow->base.rect.y + vertLen - 5 - (arrow->base.rect.height - 4),
                    5,
                    (int)arrow->base.foreColor);
                bitmap_DrawHLine_531BEE(bitmap,
                    0,
                    arrow->base.rect.x + arrow->base.rect.width - 4,
                    arrow->base.rect.height + arrow->base.rect.y + vertLen - arrow->base.rect.height,
                    3,
                    (int)arrow->base.foreColor);
            }
        }
    }
    result = arrow->animFlags & 3;
    if ( result == 2 )
    {
        if ( (dir & 3) != 0 )
            dir ^= 3;
        if ( (dir & 0xC) != 0 )
            dir ^= 0xC;
        if ( (dir & 0x30) != 0 )
            dir ^= 0x30;
        if ( (dir & 0xC0) != 0 )
            dir ^= 0xC0;
        if ( (dir & 0xC00) != 0 )
            dir ^= 0xF00;
        if ( (dir & 0x100) != 0 )
        {
            mirVertRaw = arrow->cachedOffset;
        }
        else
        {
            if ( (dir & 0x400) != 0 )
                mirVertFromHoriz = arrow->cachedOffset - (arrow->base.rect.width - 4);
            else
                mirVertFromHoriz = 0;
            mirVertRaw = mirVertFromHoriz;
        }
        if ( mirVertRaw <= arrow->base.rect.height - 4 )
            mirVertClamp = mirVertRaw < 0 ? 0 : mirVertRaw;
        else
            mirVertClamp = arrow->base.rect.height - 4;
        vertLen = mirVertClamp;
        if ( (dir & 0x200) != 0 )
        {
            mirHorizRaw = arrow->cachedOffset;
        }
        else
        {
            if ( (dir & 0x800) != 0 )
                mirHorizFromVert = arrow->cachedOffset - (arrow->base.rect.height - 4);
            else
                mirHorizFromVert = 0;
            mirHorizRaw = mirHorizFromVert;
        }
        if ( mirHorizRaw <= arrow->base.rect.width - 4 )
            mirHorizClamp = mirHorizRaw < 0 ? 0 : mirHorizRaw;
        else
            mirHorizClamp = arrow->base.rect.width - 4;
        result = mirHorizClamp;
        horizLen = mirHorizClamp;
    }
    if ( vertLen )
    {
        if ( (dir & 2) != 0 )
        {
            result = (int)(intptr_t)bitmap_DrawVLine_531D2C(bitmap,
                                            0,
                                            arrow->base.rect.x + 2,
                                            arrow->base.rect.y + 2,
                                            vertLen,
                                            (int)arrow->base.foreColor);
        }
        else if ( (dir & 1) != 0 )
        {
            result = (int)(intptr_t)bitmap_DrawVLine_531D2C(bitmap,
                                            0,
                                            arrow->base.rect.x + 2,
                                            arrow->base.rect.y + arrow->base.rect.height - 2 - vertLen,
                                            vertLen,
                                            (int)arrow->base.foreColor);
        }
        else if ( (dir & 8) != 0 )
        {
            result = (int)(intptr_t)bitmap_DrawVLine_531D2C(bitmap,
                                            0,
                                            arrow->base.rect.x + arrow->base.rect.width - 3,
                                            arrow->base.rect.y + 2,
                                            vertLen,
                                            (int)arrow->base.foreColor);
        }
        else if ( (dir & 4) != 0 )
        {
            result = (int)(intptr_t)bitmap_DrawVLine_531D2C(bitmap,
                                            0,
                                            arrow->base.rect.x + arrow->base.rect.width - 3,
                                            arrow->base.rect.y + arrow->base.rect.height - 2 - vertLen,
                                            vertLen,
                                            (int)arrow->base.foreColor);
        }
    }
    if ( horizLen )
    {
        if ( (dir & 0x20) != 0 )
        {
            return (int)(intptr_t)bitmap_DrawHLine_531BEE(bitmap,
                                        0,
                                        arrow->base.rect.x + 2,
                                        arrow->base.rect.y + 2,
                                        horizLen,
                                        (int)arrow->base.foreColor);
        }
        else if ( (dir & 0x10) != 0 )
        {
            return (int)(intptr_t)bitmap_DrawHLine_531BEE(bitmap,
                                        0,
                                        arrow->base.rect.x + arrow->base.rect.width - 2 - horizLen,
                                        arrow->base.rect.y + 2,
                                        horizLen,
                                        (int)arrow->base.foreColor);
        }
        else if ( (dir & 0x80) != 0 )
        {
            return (int)(intptr_t)bitmap_DrawHLine_531BEE(bitmap,
                                        0,
                                        arrow->base.rect.x + 2,
                                        arrow->base.rect.y + arrow->base.rect.height - 3,
                                        horizLen,
                                        (int)arrow->base.foreColor);
        }
        else if ( (dir & 0x40) != 0 )
        {
            return (int)(intptr_t)bitmap_DrawHLine_531BEE(bitmap,
                                        0,
                                        arrow->base.rect.x + arrow->base.rect.width - 2 - horizLen,
                                        arrow->base.rect.y + arrow->base.rect.height - 3,
                                        horizLen,
                                        (int)arrow->base.foreColor);
        }
    }
    return result;
}

/* ------------------------------------------------------------------ */
/*  Editor: properties form + animation sub-form.                      */
/* ------------------------------------------------------------------ */

#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl sarr_EditProperties_4FBCDB(struct sarr_instance *arrow)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

