/**
 * @file sanim.c
 * @brief SANIM -- the ANIM SCROBJECT type driver. The whole driver: the
 *        module-init + the 19-slot vtable, the metadata/lifecycle path
 *        (Query / Create / Destroy / Load / Save), the playback content path
 *        (Refresh / Interpolate / Render / Modify + the two blocky16 blit
 *        callbacks), the editor slots (EditProperties + import dialog, stubs in
 *        the playable build) and the property Set/Get accessors.
 *
 * SANIM is a service-driven driver: it opens an ANIM through the INSANE
 * @b animplay service (creating an @ref animplay_handle), installs one of its
 * blit callbacks in @b blocky16 via @ref blocky16_Configure_52C5E1 and lets the
 * animplay service drive blocky16 to decode each frame; blocky16 then calls the
 * installed callback to put the frame on screen. It never decodes video itself.
 *
 * Original source file: Fett\source\O_anim.c
 */

#include <stdint.h>  /* intptr_t */
#include <stdio.h>   /* sscanf, sprintf */
#include <string.h>  /* memset, strcpy, strcat, _stricmp */

#include "sanim/sanim.h"
#include "lecshare/log.h"      /* lec_LogMessage_550950 */
#include "insane/memory.h"     /* insane_Memory_708658 */
#include "insane/stdfile.h"    /* insane_File_708644 */
#include "insane/services.h"   /* insane_AnimPlay / Video / Gui slots */
#include "insane/bitmap.h"     /* bitmap_BlitDefault_52EAA7, rect_IntersectRect */
#include "str/str.h"           /* str_SkipTokens / str_TrimString */
#include "dirtyrect/dirtyrect.h"     /* dirtyrect_AddRectMerge_50309C */
#include "blocky16/blocky16.h" /* blocky16_Configure_52C5E1 */
#include "hal/types.h"         /* struct hal_color_rgba (Render palette) */

_Static_assert(sizeof(struct sanim_instance) == 1052, "sanim_instance must be 1052 bytes");

/* ------------------------------------------------------------------ */
/*  String-literal constants (O_anim.c .rdata).                        */
/* ------------------------------------------------------------------ */

static char       LECMODULE_SWE_ANIM_60EE28[] = "LECMODULE=swe_anim";
static char       SCROBJECT_ANIM_60EE3C[]     = "SCROBJECT=anim";
static char       SCROBJECT_ANIM_60EE4C[]     = "SCROBJECT=anim";       /* writable: UnregisterService strips in place */
static char       LECMODULE_SWE_ANIM_60EE5C[] = "LECMODULE=swe_anim";   /* writable: UnregisterService strips in place */

static const char aA_19[] = "a";
static char ANIMATION_60EE74[] = "Animation";
static char ANIMATION_SCREEN_OBJECT_SHORT_DESCRIPTION_60EE80[] = "Animation Screen Object (Short description)";
static char ANIMATION_SCREEN_OBJECT_LONG_DESCRIPTION_60EEAC[]  = "Animation Screen Object (Long description)";
static char ANIM_60EED8[]      = "ANIM";
static char ANIMATION_60EEE0[] = "Animation";

static const char O_ANIM_C_60EEEC[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_anim.c";
static const char O_ANIM_C_60EF14[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_anim.c";
static const char O_ANIM_C_60EF5C[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_anim.c";
static const char O_ANIM_C_60EFA4[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_anim.c";

/* Save() format + indent strings. One indent unit is a single space. */
static const char asc_60EFEC[]  = " ";       /* one indent unit */
static const char S_ANIM_60EFF0[]      = "%sANIM\n";
static const char S_LX_D_D_60EFF8[]    = "%s   %lx %d %d\n";
static const char S_LD_LD_D_D_D_60F008[] = "%s   %ld %ld %d %d %d\n";
static const char S_60F020[]   = "%s   \n";
static const char S_S_60F028[] = "%s   %s\n";
static const char S_S_60F034[] = "%s   %s\n";

static char sanim_EmptyString_669BDC[1] = "";

/* ------------------------------------------------------------------ */
/*  Module globals (O_anim.c .data / .bss).                            */
/* ------------------------------------------------------------------ */

struct lec_share *sanim_Share_669B00;
void             *sanim_Config_669BD0;
static char       sanim_Buffer_669B08[200];     /* file read-line scratch */

/* Render stores its target bitmap here (nothing reads it back); ConvTable keeps
   the last colour-conversion table for the redraw of blocky16's last frame;
   BlitActive brackets the BlitCore call of the Interpolate callback. */
static struct insane_bitmap *sanim_RenderBitmap_669BD4;
static int                  *sanim_ConvTable_669BD8;
static int                   sanim_BlitActive_6BEE90;

/* Direct-blit frames still to skip: starts at 1, so the first direct-blit frame
   of the process is not blitted. */
static int sanim_FrameSkipCount_60EE10 = 1;

struct lec_module_vtable sanim_ModuleVtable_60ED58 = {
    &sanim_Init_4F2C20,
    &sanim_Shutdown_4F2C61,
    &sanim_Startup_4F2C87,
    &sanim_Cleanup_4F2C8E,
};

/* The slots take the generic struct sobj_instance; the definitions take this
 * driver's struct sanim_instance (or fewer arguments than the callers push), so
 * those entries are cast to the slot type. All slots are cdecl: the caller
 * pushes and pops every argument, extra trailing arguments are not read. */
struct scrobject_vtable sanim_ObjectVtable_60ED68 = {
    &sanim_Query_4F2C93,
    (int (__cdecl *)(void **))&sanim_Create_4F2CF8,
    (int (__cdecl *)(void **))&sanim_Destroy_4F2D80,
    (int (__cdecl *)(void *, struct sobj_instance *))&sanim_Load_4F2E21,
    (int (__cdecl *)(void *, struct sobj_instance *, int))&sanim_Save_4F2FAB,
    &sanim_ObjCleanup_4F30E4,
    &sanim_Finalize_4F30E9,
    (void (__cdecl *)(struct sobj_instance *))&sanim_PostLoad_4F30EE,
    (int (__cdecl *)(struct sobj_instance *, int))&sanim_Refresh_4F30FC,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&sanim_Interpolate_4F3201,
    (int (__cdecl *)(struct sobj_instance *, struct insane_bitmap *, struct rect_xywh *, int, int))&sanim_Render_4F3412,
    (int (__cdecl *)(struct sobj_instance *))&sanim_Modify_4F3630,
    (int (__cdecl *)(struct sobj_instance *))&sanim_EditProperties_4F3643,
    (int (__cdecl *)(struct sobj_instance *))&sanim_ImportAnimation_4F3806,
    (void (__cdecl *)(struct sobj_instance *))&sanim_Export_4F389B,
    (int (__cdecl *)(struct sobj_instance *, int, int *, int *, int, int, int))&sanim_DragOverride_4F38A0,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&sanim_OnClick_4F38A7,
    (int (__cdecl *)(struct sobj_instance *, int, char *, char *, int, int))&sanim_SetProperty_4F38AE,
    (int (__cdecl *)(struct sobj_instance *, int, void *, void *, void *, void *))&sanim_GetProperty_4F3976,
};

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl sanim_Init_4F2C20(struct lec_share *share, void *config)
{
    sanim_Share_669B00 = share;
    sanim_Config_669BD0 = config;
    share->RegisterService_50BB16((char *)LECMODULE_SWE_ANIM_60EE28, &sanim_ModuleVtable_60ED58);
    sanim_Share_669B00->RegisterService_50BB16((char *)SCROBJECT_ANIM_60EE3C, &sanim_ObjectVtable_60ED68);
    return 0;
}

int sanim_Shutdown_4F2C61(void)
{
    sanim_Share_669B00->UnregisterService_50BBDE((char *)SCROBJECT_ANIM_60EE4C);
    return sanim_Share_669B00->UnregisterService_50BBDE((char *)LECMODULE_SWE_ANIM_60EE5C);
}

int sanim_Startup_4F2C87(void)
{
    return 0;
}

void sanim_Cleanup_4F2C8E(void)
{
}

/* ------------------------------------------------------------------ */
/*  Metadata + instance lifecycle.                                     */
/* ------------------------------------------------------------------ */

char *__cdecl sanim_Query_4F2C93(int cmd)
{
    char *result;

    switch ( cmd )
    {
        case 0:  result = ANIMATION_60EE74; break;
        case 1:  result = ANIMATION_SCREEN_OBJECT_SHORT_DESCRIPTION_60EE80; break;
        case 2:  result = ANIMATION_SCREEN_OBJECT_LONG_DESCRIPTION_60EEAC; break;
        case 3:  result = ANIM_60EED8; break;
        case 4:  result = ANIMATION_60EEE0; break;
        case 5:  result = (char *)aA_19; break;
        default: result = sanim_EmptyString_669BDC; break;
    }
    return result;
}

int __cdecl sanim_Create_4F2CF8(struct sanim_instance **outInstance)
{
    struct sanim_instance *object;

    *outInstance = insane_Memory_708658->Alloc_55032D(1052, O_ANIM_C_60EEEC, 176);
    if ( *outInstance == 0 )
        return (*outInstance != 0) - 1;
    object = *outInstance;
    memset(*outInstance, 0, 1052);
    object->fps = 12;
    object->spoolSize = 512000;
    object->maxFrameSize = 512000;
    return 0;
}

int __cdecl sanim_Destroy_4F2D80(struct sanim_instance **instance)
{
    int result;
    struct sanim_instance *object;

    object = *instance;
    sanim_StopPlayback_4F39CC();
    if ( !instance )
        return lec_LogMessage_550950("%s line %d: Free Null handle.", O_ANIM_C_60EF14, 215);
    if ( !object )
        return lec_LogMessage_550950("%s line %d: Free Null object.", O_ANIM_C_60EF5C, 216);
    if ( object->animHandle )
        insane_AnimPlay_708610->Close_50A477(&object->animHandle);
    if ( *instance )
        insane_Memory_708658->Free_550477(*instance, O_ANIM_C_60EFA4, 226);
    result = (int)(intptr_t)instance;
    *instance = 0;
    return result;
}

int __cdecl sanim_Load_4F2E21(void *file, struct sanim_instance *instance)
{
    char *pathText;
    char *nameText;

    insane_File_708644->ReadLine_51D467(file, sanim_Buffer_669B08, 199);
    insane_File_708644->ReadLine_51D467(file, sanim_Buffer_669B08, 199);
    sscanf(sanim_Buffer_669B08, "%lx %d %d", &instance->playFlags, &instance->fps, &instance->loopCount);
    insane_File_708644->ReadLine_51D467(file, sanim_Buffer_669B08, 79);
    sscanf(sanim_Buffer_669B08, "%ld %ld %d %d %d",
           &instance->maxFrameSize, &instance->spoolSize,
           &instance->offsetX, &instance->offsetY, &instance->playOnce);
    insane_File_708644->ReadLine_51D467(file, sanim_Buffer_669B08, 79);
    insane_File_708644->ReadLine_51D467(file, sanim_Buffer_669B08, 79);
    pathText = str_SkipTokens_505307(sanim_Buffer_669B08, 0);
    str_TrimString_505220(instance->animBasePath, pathText);
    insane_File_708644->ReadLine_51D467(file, sanim_Buffer_669B08, 79);
    nameText = str_SkipTokens_505307(sanim_Buffer_669B08, 0);
    /* Guard: the trimmed line is cut to animFileName[64]. */
    str_TrimStringTo(instance->animFileName, sizeof(instance->animFileName), nameText);
    strcpy(instance->backupBasePath, instance->animBasePath);
    strcpy(instance->backupFileName, instance->animFileName);
    return 0;
}

int __cdecl sanim_Save_4F2FAB(void *file, struct sanim_instance *instance, int indent)
{
    int i;
    char indentText[80];
    struct sanim_instance *object;

    object = instance;
    indentText[0] = 0;
    for ( i = 0; i < indent; ++i )
        strcat(indentText, asc_60EFEC);
    insane_File_708644->Printf_51D50C(file, (char *)S_ANIM_60EFF0, indentText);
    insane_File_708644->Printf_51D50C(file, (char *)S_LX_D_D_60EFF8, indentText,
                                      object->playFlags, object->fps, object->loopCount);
    insane_File_708644->Printf_51D50C(file, (char *)S_LD_LD_D_D_D_60F008, indentText,
                                      object->maxFrameSize, object->spoolSize,
                                      object->offsetX, object->offsetY, object->playOnce);
    insane_File_708644->Printf_51D50C(file, (char *)S_60F020, indentText);
    insane_File_708644->Printf_51D50C(file, (char *)S_S_60F028, indentText, object->animBasePath);
    insane_File_708644->Printf_51D50C(file, (char *)S_S_60F034, indentText, object->animFileName);
    return 0;
}

void sanim_ObjCleanup_4F30E4(void)
{
}

void sanim_Finalize_4F30E9(void)
{
}

void __cdecl sanim_PostLoad_4F30EE(struct sanim_instance *instance)
{
    (void)instance;
}

/* ------------------------------------------------------------------ */
/*  Content path -- playback pipeline.                                 */
/* ------------------------------------------------------------------ */

int __cdecl sanim_Refresh_4F30FC(struct sanim_instance *instance)
{
    int result;
    char path[264];
    struct sanim_instance *object;

    result = 0;
    object = instance;
    if ( instance->animHandle )
        insane_AnimPlay_708610->Close_50A477(&object->animHandle);
    sanim_StopPlayback_4F39CC();
    if ( object->backupFileName[0] )
    {
        sprintf(path, "%s%s", object->backupBasePath, object->backupFileName);
        if ( object->fps )
            result = insane_AnimPlay_708610->Open_50A112(&object->animHandle, path, object->fps,
                                                         object->spoolSize, object->maxFrameSize, 12);
        else
            result = insane_AnimPlay_708610->Open_50A112(&object->animHandle, path, 1,
                                                         object->spoolSize, object->maxFrameSize, 12);
        if ( !result )
        {
            object->endOfStream = 0;
            result = (int)(intptr_t)object;
            if ( (object->playFlags & 2) == 0 )
                sanim_StopPlayback_4F39CC();
        }
    }
    object->dirtyFlag = 0;
    return result;
}

int __cdecl sanim_Interpolate_4F3201(struct sanim_instance *instance)
{
    int result;
    hal_color_rgba *palette;
    struct insane_bitmap *screenBitmap;
    int budgetBefore;
    int frameFlags;
    int status;
    int decodeBudget;
    int paletteFlags;
    struct sanim_instance *object;
    int needsRedraw;

    needsRedraw = 0;
    result = (int)(intptr_t)instance;
    object = instance;
    if ( instance->dirtyFlag )
    {
        if ( object->animHandle )
        {
            if ( (object->playFlags & 3) != 0 )
            {
                result = insane_AnimPlay_708610->IsBusy_50A5A8(object->animHandle);
                if ( result && !object->endOfStream )
                {
                    frameFlags = 0;
                    paletteFlags = 0;
                    decodeBudget = 4;
                    blocky16_Configure_52C5E1(1, (void *)&sanim_BlockyCallback_4F3A55, 0);
                    do
                    {
                        /* The video GetPalette slot returns the palette as int *;
                           DecodeFrame takes the same pointer as hal_color_rgba *. */
                        palette = (hal_color_rgba *)insane_Video_70861C->GetPalette_4E7F87();
                        screenBitmap = insane_Video_70861C->GetInfo_4E7B9F();
                        status = insane_AnimPlay_708610->DecodeFrame_50A385(
                                     object->animHandle,
                                     screenBitmap,
                                     &object->base.rect,
                                     object->base.rect.x - object->offsetX,
                                     object->base.rect.y - object->offsetY,
                                     palette,
                                     &frameFlags,
                                     &paletteFlags,
                                     1,
                                     0);
                        budgetBefore = decodeBudget--;
                    }
                    while ( budgetBefore
                         && !frameFlags
                         && insane_AnimPlay_708610->IsBusy_50A5A8(object->animHandle)
                         && (status == 5 || status == 0 || status == 1) );
                    result = blocky16_Configure_52C5E1(1, (void *)0, 0);
                    if ( status == 4 )
                    {
                        /* Quirk: both branches set endOfStream (Loop == Once). */
                        if ( object->playOnce )
                        {
                            result = (int)(intptr_t)object;
                            object->endOfStream = 1;
                        }
                        else
                        {
                            object->endOfStream = 1;
                        }
                    }
                    if ( status < 0 || !object->fps )
                    {
                        sanim_StopPlayback_4F39CC();
                        object->endOfStream = 1;
                    }
                }
            }
            else
            {
                result = insane_AnimPlay_708610->IsBusy_50A5A8(object->animHandle);
                needsRedraw = result;
            }
        }
    }
    else
    {
        needsRedraw = 1;
    }
    if ( needsRedraw )
    {
        result = (int)(intptr_t)object;
        if ( (object->playFlags & 2) == 0 )
        {
            result = object->playFlags & 1;
            if ( !result )
                dirtyrect_AddRectMerge_50309C(&object->base.rect);
        }
        object->dirtyFlag = 1;
    }
    return result;
}

int __cdecl sanim_Render_4F3412(struct sanim_instance *instance,
                                struct insane_bitmap *bitmap, struct rect_xywh *clipRect)
{
    int result;
    int frameFlags;
    int paletteFlags;
    int status;
    struct rect_xywh drawRect;
    struct sanim_instance *object;
    hal_color_rgba palette[256];

    status = 0;
    memset(&drawRect, 0, sizeof(drawRect));
    object = instance;
    sanim_RenderBitmap_669BD4 = bitmap;
    result = instance->playFlags & 2;
    if ( !result
      && (!clipRect || (result = rect_IntersectRect_5507E3(&drawRect, &object->base.rect, clipRect)) == 0) )
    {
        if ( object->animHandle )
        {
            frameFlags = 0;
            paletteFlags = 0;
            if ( !object->endOfStream )
            {
                blocky16_Configure_52C5E1(1, (void *)&sanim_RenderCallback_4F39D1, 0);
                status = insane_AnimPlay_708610->DecodeFrame_50A385(
                             object->animHandle,
                             bitmap,
                             &drawRect,
                             object->base.rect.x - object->offsetX,
                             object->base.rect.y - object->offsetY,
                             palette,
                             &frameFlags,
                             &paletteFlags,
                             1,
                             0);
                result = blocky16_Configure_52C5E1(1, (void *)0, 0);
            }
            if ( !frameFlags )
            {
                result = sanim_RenderCallback_4F39D1(bitmap, &drawRect,
                                                     object->base.rect.x - object->offsetX,
                                                     object->base.rect.y - object->offsetY,
                                                     NULL, NULL, NULL);
            }
            if ( status == 4 )
            {
                if ( object->playOnce )
                {
                    result = (int)(intptr_t)object;
                    object->endOfStream = 1;
                }
                else
                {
                    object->endOfStream = 1;
                }
            }
            if ( status < 0 || !object->fps )
            {
                sanim_StopPlayback_4F39CC();
                object->endOfStream = 1;
            }
        }
        else
        {
            result = (int)(intptr_t)object;
            if ( !object->fps )
                return sanim_RenderCallback_4F39D1(bitmap, &drawRect,
                                                   object->base.rect.x, object->base.rect.y,
                                                   NULL, NULL, NULL);
        }
    }
    return result;
}

int __cdecl sanim_Modify_4F3630(struct sanim_instance *instance)
{
    return sanim_Refresh_4F30FC(instance);
}

/* ------------------------------------------------------------------ */
/*  Editor (stubs in the playable build).                              */
/* ------------------------------------------------------------------ */

#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl sanim_EditProperties_4F3643(struct sanim_instance *instance)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl sanim_ImportAnimation_4F3806(struct sanim_instance *instance)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

void sanim_Export_4F389B(void)
{
}

int sanim_DragOverride_4F38A0(void)
{
    return 0;
}

int sanim_OnClick_4F38A7(void)
{
    return 0;
}

int __cdecl sanim_SetProperty_4F38AE(struct sanim_instance *instance, int propId,
                                     char *pathOrValue, char *fileName, int force)
{
    if ( propId == 1 )
    {
        if ( pathOrValue
          && fileName
          && (_stricmp(pathOrValue, instance->backupBasePath)
           || _stricmp(fileName, instance->backupFileName)
           || force) )
        {
            strcpy(instance->backupBasePath, pathOrValue);
            strcpy(instance->backupFileName, fileName);
            sanim_Refresh_4F30FC(instance);
        }
    }
    else if ( propId == 3 )
    {
        instance->fps = (int)(intptr_t)pathOrValue;
        sanim_Refresh_4F30FC(instance);
    }
    return 0;
}

int __cdecl sanim_GetProperty_4F3976(struct sanim_instance *instance, int propId, int *outValue)
{
    int isPlaying;

    if ( propId == 2 && outValue )
    {
        isPlaying = instance->animHandle != NULL && !instance->endOfStream;
        *outValue = isPlaying;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Playback callbacks + teardown.                                     */
/* ------------------------------------------------------------------ */

void sanim_StopPlayback_4F39CC(void)
{
}

int __cdecl sanim_RenderCallback_4F39D1(struct insane_bitmap *targetBitmap, struct rect_xywh *clipRect,
                                        int x, int y, struct insane_bitmap *frameBitmap,
                                        unsigned short *palette, int *convTable)
{
    struct insane_bitmap *cachedFrame;

    if ( frameBitmap )
    {
        sanim_ConvTable_669BD8 = convTable;
        bitmap_BlitDefault_52EAA7(targetBitmap, clipRect, x, y, frameBitmap, palette, convTable);
    }
    else
    {
        cachedFrame = 0;
        blocky16_Configure_52C5E1(3, (void *)&cachedFrame, 0);
        if ( cachedFrame )
            bitmap_BlitDefault_52EAA7(targetBitmap, clipRect, x, y, cachedFrame, palette,
                                      sanim_ConvTable_669BD8);
    }
    return 1;
}

int __cdecl sanim_BlockyCallback_4F3A55(struct insane_bitmap *targetBitmap, struct rect_xywh *clipRect,
                                        int x, int y, int *frameBitmap,
                                        unsigned short *palette, int *convTable)
{
    (void)targetBitmap;
    (void)palette;
    if ( frameBitmap )
    {
        sanim_ConvTable_669BD8 = convTable;
        sanim_BlitActive_6BEE90 = 1;
        if ( sanim_FrameSkipCount_60EE10 )
            --sanim_FrameSkipCount_60EE10;
        else
            insane_Video_70861C->BlitLookup_4E7BC8((struct insane_bitmap *)frameBitmap, x, y, clipRect, convTable);
        sanim_BlitActive_6BEE90 = 0;
    }
    return 0;
}
