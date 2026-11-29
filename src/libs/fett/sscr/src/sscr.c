/**
 * @file sscr.c
 * @brief SSCR -- the SCROLL SCROBJECT type driver. The whole driver: the
 *        module-init + the 4-slot module vtable + the 19-slot object vtable,
 *        the metadata/lifecycle path (Query / Create / Destroy / Load / Save),
 *        the content path (Refresh / PopulateRowCache / ScrollCallback /
 *        Interpolate / Render / Modify), and the editor (EditProperties +
 *        the button callback + the Appearance / Animation sub-forms + the
 *        OnClick / SetProperty / GetProperty slots).
 *
 * The visible row strings are read from a CSV database through @c database.lib.
 *
 * Original source file: Fett\source\O_scroll.c
 */

#include <stdint.h>  /* intptr_t */
#include <stdio.h>   /* sprintf, sscanf */
#include <string.h>  /* memset, strcpy, strcat, strcmp */

#include "sscr/sscr.h"
#include "lecshare/log.h"      /* lec_LogMessage_550950 */
#include "insane/memory.h"     /* insane_Memory_708658 */
#include "insane/stdfile.h"    /* insane_File_708644 */
#include "insane/services.h"   /* insane_Text_70862C, insane_Gui_708640, insane_Script_70865C */
#include "script/service.h"    /* struct insane_script_vtable (Execute_510881) */
#include "insane/bitmap.h"     /* bitmap_FillRect_530830 */
#include "rect/rect.h"         /* rect_IntersectRect_5507E3, rect_PointInRect_5508FB */
#include "str/str.h"           /* str_SkipTokens_505307 / str_TrimString_505220 */
#include "dirtyrect/dirtyrect.h"     /* dirtyrect_AddRect_50306E */
#include "swe/sobj.h"          /* sobj_DrawBackground / sobj_DrawFrame / sobj_SetAction */
#include "database/database.h" /* database_Open / Close / RecordCount / SeekLine / ... */

/* ------------------------------------------------------------------ */
/*  game.lib functions without a public header.                        */
/* ------------------------------------------------------------------ */

/* Defined in game.lib (game_roguepc.c, game/roguepc.h); sscr sits below
   game.lib, so it is declared here and resolved at the final link. The
   sscr_tests TU provides its own definitions. */
extern int __cdecl game_ForceFrameUpdate_4EAF35(void);
extern int swe_UpdateDatabasePath_5085A3(char *outBasePath, char *outFileName,
                                         int *param2, int *param3);

/* ------------------------------------------------------------------ */
/*  String-literal constants (O_scroll.c .rdata).                      */
/* ------------------------------------------------------------------ */

static char LECMODULE_SWE_SCROLL_610C24[] = "LECMODULE=swe_scroll";
static char SCROBJECT_SCROLL_610C3C[]     = "SCROBJECT=scroll";
static char SCROBJECT_SCROLL_610C50[]     = "SCROBJECT=scroll";    /* writable: UnregisterService strips in place */
static char LECMODULE_SWE_SCROLL_610C64[] = "LECMODULE=swe_scroll"; /* writable: UnregisterService strips in place */

static char SCROLL_610C80[]  = "Scroll";
static char SCROLL_SCREEN_OBJECT_SHORT_DESCRIPTION_610C88[] = "Scroll Screen Object (Short description)";
static char SCROLL_SCREEN_OBJECT_LONG_DESCRIPTION_610CB4[]  = "Scroll Screen Object (Long description)";
static char SCRL_610CDC[]    = "SCRL";
static char SCROLL_610CE4[]  = "Scroll";
static char aS_9[]           = "s";

static char O_SCROLL_C_610CEC[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_scroll.c";
static char O_SCROLL_C_610D18[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_scroll.c";
static char O_SCROLL_C_610D64[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_scroll.c";
static char O_SCROLL_C_610DB0[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_scroll.c";
static char O_SCROLL_C_610E80[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_scroll.c";
static char O_SCROLL_C_610EAC[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_scroll.c";

/* sscr_Load sscanf formats and the Refresh measure string (.rdata). */
static const char S_LD_LX_LX_D_D_D_D_D_load[] = "%ld %lx %lx %d %d %d %d %d";
static const char S_D_D_D_D_load[]            = "%d %d %d %d";
static const char S_D_D_load[]                = "%d %d";
static const char S_F02D_ABC[]                = "^f%02dABC";

/* sscr_Save formats (.rdata); asc_610E0C is the one-space indent unit. */
static const char asc_610E0C[]           = " ";
static char S_SCRL_610E10[]              = "%sSCRL\n";
static char S_LD_LX_LX_D_D_D_D_D_610E18[] = "%s   %ld %lx %lx %d %d %d %d %d\n";
static char S_D_D_D_D_610E3C[]           = "%s   %d %d %d %d\n";
static char S_S_610E50[]                 = "%s   %s\n";
static char S_S_610E5C[]                 = "%s   %s\n";
static char S_D_D_610E68[]               = "%s   %d %d\n";

/* ------------------------------------------------------------------ */
/*  Form scratch + empty strings (O_scroll.c .bss).                    */
/* ------------------------------------------------------------------ */

/* Query default; the empty path / file name SetProperty propId 2 copies. */
static char sscr_str_Empty_66AF90[4];
static char sscr_str_EmptyDbPath_66AF94[4];
static char sscr_str_EmptyDbFile_66AF98[8];

/* ------------------------------------------------------------------ */
/*  Dropdown item tables (O_scroll.c .data char * arrays).             */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/*  Module-owned globals (O_scroll.c .data / .bss).                    */
/* ------------------------------------------------------------------ */

struct lec_share     *sscr_Share_66AF68;
void                 *sscr_Config_66AF6C;
   /* object edited by the forms */

static char sscr_Buffer_669BE0[5000];   /* file read-line scratch */

/* ------------------------------------------------------------------ */
/*  Editor form tables (O_scroll.c .data).                             */
/* ------------------------------------------------------------------ */

struct lec_module_vtable sscr_ModuleVtable_610BC8 = {
    &sscr_Init_4F3AC0,
    &sscr_Shutdown_4F3B01,
    &sscr_Startup_4F3B27,
    &sscr_Cleanup_4F3B2E,
};

/* The slots take struct sobj_instance * and the full slot argument list; the
 * driver functions take struct sscr_instance * and only the arguments they
 * read, so those entries are cast to the slot type (cdecl: the caller pops,
 * extra trailing arguments are harmless). */
struct scrobject_vtable sscr_ObjectVtable_610BD8 = {
    &sscr_Query_4F3B33,
    (int (__cdecl *)(void **))&sscr_Create_4F3B98,
    (int (__cdecl *)(void **))&sscr_Destroy_4F3C65,
    (int (__cdecl *)(void *, struct sobj_instance *))&sscr_Load_4F3D22,
    (int (__cdecl *)(void *, struct sobj_instance *, int))&sscr_Save_4F3EBD,
    &sscr_ObjCleanup_4F4033,
    &sscr_Finalize_4F4038,
    (void (__cdecl *)(struct sobj_instance *))&sscr_PostLoad_4F403D,
    (int (__cdecl *)(struct sobj_instance *, int))&sscr_Refresh_4F4042,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&sscr_Interpolate_4F4757,
    (int (__cdecl *)(struct sobj_instance *, struct insane_bitmap *, struct rect_xywh *, int, int))&sscr_Render_4F499B,
    (int (__cdecl *)(struct sobj_instance *))&sscr_Modify_4F4E08,
    (int (__cdecl *)(struct sobj_instance *))&sscr_EditProperties_4F4E7E,
    (int (__cdecl *)(struct sobj_instance *))&sscr_ImportFile_4F571A,
    (void (__cdecl *)(struct sobj_instance *))&sscr_Export_4F571F,
    (int (__cdecl *)(struct sobj_instance *, int, int *, int *, int, int, int))&sscr_DragOverride_4F5724,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&sscr_OnClick_4F572B,
    (int (__cdecl *)(struct sobj_instance *, int, char *, char *, int, int))&sscr_SetProperty_4F57C0,
    (int (__cdecl *)(struct sobj_instance *, int, void *, void *, void *, void *))&sscr_GetProperty_4F5B1B,
};

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl sscr_Init_4F3AC0(struct lec_share *share, void *param)
{
    sscr_Share_66AF68  = share;
    sscr_Config_66AF6C = param;
    share->RegisterService_50BB16(LECMODULE_SWE_SCROLL_610C24, &sscr_ModuleVtable_610BC8);
    sscr_Share_66AF68->RegisterService_50BB16(SCROBJECT_SCROLL_610C3C, &sscr_ObjectVtable_610BD8);
    return 0;
}

int __cdecl sscr_Shutdown_4F3B01(void)
{
    sscr_Share_66AF68->UnregisterService_50BBDE(SCROBJECT_SCROLL_610C50);
    return sscr_Share_66AF68->UnregisterService_50BBDE(LECMODULE_SWE_SCROLL_610C64);
}

int __cdecl sscr_Startup_4F3B27(void)
{
    return 0;
}

void __cdecl sscr_Cleanup_4F3B2E(void)
{
}

/* ------------------------------------------------------------------ */
/*  Metadata + instance lifecycle.                                     */
/* ------------------------------------------------------------------ */

char *__cdecl sscr_Query_4F3B33(int cmd)
{
    char *result;

    switch ( cmd )
    {
        case 0:  result = SCROLL_610C80; break;
        case 1:  result = SCROLL_SCREEN_OBJECT_SHORT_DESCRIPTION_610C88; break;
        case 2:  result = SCROLL_SCREEN_OBJECT_LONG_DESCRIPTION_610CB4; break;
        case 3:  result = SCRL_610CDC; break;
        case 4:  result = SCROLL_610CE4; break;
        case 5:  result = aS_9; break;
        default: result = sscr_str_Empty_66AF90; break;
    }
    return result;
}

int __cdecl sscr_Create_4F3B98(struct sscr_instance **outInstance)
{
    struct sscr_instance *instance;

    *outInstance = insane_Memory_708658->Alloc_55032D(2864, O_SCROLL_C_610CEC, 180);
    if ( *outInstance == 0 )
        return (*outInstance != 0) - 1;
    instance = *outInstance;
    memset(*outInstance, 0, 2864);
    instance->paddingRight      = 5;
    instance->paddingLeft       = 5;
    instance->paddingBottom     = 5;
    instance->paddingTop        = 5;
    instance->alphaEnd          = 255;
    instance->alphaStart        = 255;
    instance->selectedTextColor = 0xFF000000u;
    instance->selectedFillColor = 0xFFFFFFFFu;
    return 0;
}

int __cdecl sscr_Destroy_4F3C65(struct sscr_instance **instance)
{
    int result;
    struct sscr_instance *self;

    self = *instance;
    if ( !instance )
        return lec_LogMessage_550950("%s line %d: Free Null handle.", O_SCROLL_C_610D18, 207);
    if ( !self )
        return lec_LogMessage_550950("%s line %d: Free Null object.", O_SCROLL_C_610D64, 208);
    if ( self->dbHandle )
        database_Close_504529(self->dbHandle);
    if ( self->scrollbar )
        insane_Gui_708640->DestroyWindow_566ABD(&self->scrollbar);
    if ( *instance )
        insane_Memory_708658->Free_550477(*instance, O_SCROLL_C_610DB0, 213);
    result = (int)(intptr_t)instance;
    *instance = 0;
    return result;
}

int __cdecl sscr_Load_4F3D22(void *file, struct sscr_instance *instance)
{
    char *pathText;
    char *fileText;

    insane_File_708644->ReadLine_51D467(file, sscr_Buffer_669BE0, 79);
    insane_File_708644->ReadLine_51D467(file, sscr_Buffer_669BE0, 199);
    sscanf(sscr_Buffer_669BE0, S_LD_LX_LX_D_D_D_D_D_load,
           (long *)&instance->displayFlags,
           (unsigned long *)&instance->selectedTextColor,
           (unsigned long *)&instance->selectedFillColor,
           &instance->paddingTop,
           &instance->paddingBottom,
           &instance->paddingLeft,
           &instance->paddingRight,
           &instance->lineSpacing);
    insane_File_708644->ReadLine_51D467(file, sscr_Buffer_669BE0, 79);
    sscanf(sscr_Buffer_669BE0, S_D_D_D_D_load,
           &instance->horizSlide,
           &instance->vertSlide,
           &instance->alphaStart,
           &instance->alphaEnd);
    insane_File_708644->ReadLine_51D467(file, sscr_Buffer_669BE0, 79);
    pathText = str_SkipTokens_505307(sscr_Buffer_669BE0, 0);
    str_TrimString_505220(instance->dbPath, pathText);
    insane_File_708644->ReadLine_51D467(file, sscr_Buffer_669BE0, 79);
    fileText = str_SkipTokens_505307(sscr_Buffer_669BE0, 0);
    str_TrimString_505220(instance->dbFileName, fileText);
    insane_File_708644->ReadLine_51D467(file, sscr_Buffer_669BE0, 79);
    sscanf(sscr_Buffer_669BE0, S_D_D_load, &instance->selectedItem, &instance->displayFieldIndex);
    return 0;
}

int __cdecl sscr_Save_4F3EBD(void *file, struct sscr_instance *instance, int indent)
{
    int i;
    char indentStr[80];
    struct sscr_instance *self;

    self = instance;
    indentStr[0] = 0;
    for ( i = 0; i < indent; ++i )
        strcat(indentStr, asc_610E0C);
    insane_File_708644->Printf_51D50C(file, S_SCRL_610E10, indentStr);
    insane_File_708644->Printf_51D50C(file, S_LD_LX_LX_D_D_D_D_D_610E18, indentStr,
                                      self->displayFlags, self->selectedTextColor, self->selectedFillColor,
                                      self->paddingTop, self->paddingBottom, self->paddingLeft,
                                      self->paddingRight, self->lineSpacing);
    insane_File_708644->Printf_51D50C(file, S_D_D_D_D_610E3C, indentStr,
                                      self->horizSlide, self->vertSlide, self->alphaStart, self->alphaEnd);
    insane_File_708644->Printf_51D50C(file, S_S_610E50, indentStr, self->dbPath);
    insane_File_708644->Printf_51D50C(file, S_S_610E5C, indentStr, self->dbFileName);
    insane_File_708644->Printf_51D50C(file, S_D_D_610E68, indentStr,
                                      self->selectedItem, self->displayFieldIndex);
    return 0;
}

void __cdecl sscr_ObjCleanup_4F4033(void)
{
}

void __cdecl sscr_Finalize_4F4038(void)
{
}

void __cdecl sscr_PostLoad_4F403D(void)
{
}

void __cdecl sscr_ImportFile_4F571A(void)
{
}

void __cdecl sscr_Export_4F571F(void)
{
}

int __cdecl sscr_DragOverride_4F5724(void)
{
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Content path.                                                      */
/* ------------------------------------------------------------------ */

int __cdecl sscr_Refresh_4F4042(struct sscr_instance *instance, int force)
{
    int textHeight;
    struct database_handle *openedDb;
    int recordCount;
    int scrollbarX;
    int result;
    int scrollMax;
    int scrollRange;
    int scrollPosLow;
    int clampedScrollPos;
    int scrollMaxB;
    int scrollMaxA;
    int rowsLow;
    int clampedRows;
    char measureText[8];
    struct gui_window *oldScrollbar;
    struct sscr_instance *self;

    (void)force;
    self = instance;
    instance->base.stateFlags |= SOBJ_STATE_FIRE_ON_PRESS;
    self->contentRect = self->base.rect;
    self->contentRect.x += self->paddingLeft;
    self->contentRect.y += self->paddingTop;
    self->contentRect.width -= self->paddingRight + self->paddingLeft;
    self->contentRect.height -= self->paddingBottom + self->paddingTop;
    if ( (self->displayFlags & 4) == 0 )
    {
        self->contentRect.width -= 20;
        if ( (self->displayFlags & 4) != 0 )
            self->contentRect.x += 20;
    }
    sprintf(measureText, S_F02D_ABC, self->fontId);
    textHeight = insane_Text_70862C->MeasureHeightFull_553EEA((struct text_font *)-1, (unsigned char *)measureText);
    self->rowHeight = self->lineSpacing + textHeight;
    self->visibleRows = self->contentRect.height / self->rowHeight;
    if ( self->visibleRows <= 500 )
    {
        if ( self->visibleRows >= 1 )
            rowsLow = self->visibleRows;
        else
            rowsLow = 1;
        clampedRows = rowsLow;
    }
    else
    {
        clampedRows = 500;
    }
    self->visibleRows = clampedRows;
    if ( !self->dbHandle )
    {
        openedDb = database_Open_504158(self->dbPath, self->dbFileName);
        self->dbHandle = openedDb;
    }
    if ( self->dbHandle )
    {
        recordCount = database_RecordCount_504B3F(self->dbHandle);
        self->totalRows = recordCount;
    }
    if ( self->totalRows - self->visibleRows >= 0 )
        scrollMaxA = self->totalRows - self->visibleRows;
    else
        scrollMaxA = 0;
    if ( self->scrollPos <= scrollMaxA )
    {
        if ( self->scrollPos >= 0 )
            scrollPosLow = self->scrollPos;
        else
            scrollPosLow = 0;
        clampedScrollPos = scrollPosLow;
    }
    else
    {
        if ( self->totalRows - self->visibleRows >= 0 )
            scrollMaxB = self->totalRows - self->visibleRows;
        else
            scrollMaxB = 0;
        clampedScrollPos = scrollMaxB;
    }
    self->scrollPos = clampedScrollPos;
    sscr_PopulateRowCache_4F4538(self);
    oldScrollbar = self->scrollbar;
    self->scrollbar = 0;
    if ( (self->displayFlags & 8) == 0 )
    {
        scrollRange = self->visibleRows <= self->totalRows ? self->totalRows : self->visibleRows;
        scrollMax = self->totalRows - self->visibleRows >= 0 ? self->totalRows - self->visibleRows : 0;
        scrollbarX = (self->displayFlags & 4) != 0
                   ? self->paddingLeft + self->base.rect.x
                   : self->base.rect.width + self->base.rect.x - self->paddingRight - 15;
        insane_Gui_708640->CreateScrollbar_55DA60(&self->scrollbar, 41, 0, scrollbarX, self->contentRect.y, 15,
                                                  self->contentRect.height,
                                                  (gui_wndproc)&sscr_ScrollCallback_4F4487,
                                                  (int)(intptr_t)self, 0, 0,
                                                  self->scrollPos, scrollMax, self->visibleRows, scrollRange, 1);
        if ( self->scrollbar )
            insane_Gui_708640->InvalidateRect_566EE7(self->scrollbar, 0, 0);
    }
    if ( oldScrollbar )
        insane_Gui_708640->DestroyWindow_566ABD(&oldScrollbar);
    result = (int)(intptr_t)self;
    self->dirtyFlag = 0;
    return result;
}

int __cdecl sscr_ScrollCallback_4F4487(struct gui_window *scrollbar, int msg, int submsg,
                                       struct sscr_instance *instance, int scrollPos)
{
    (void)scrollbar;
    if ( msg == 5 )
    {
        if ( submsg == 7 || instance->scrollPos == scrollPos )
        {
            game_ForceFrameUpdate_4EAF35();
        }
        else
        {
            instance->scrollPos = scrollPos;
            sscr_PopulateRowCache_4F4538(instance);
            instance->dirtyFlag = 0;
            if ( submsg == 31 || submsg == 32 )
                game_ForceFrameUpdate_4EAF35();
            if ( (instance->base.stateFlags & SOBJ_STATE_CODE) != 0 && instance->base.scriptHandle )
                insane_Script_70865C->Execute_510881(instance->base.scriptHandle, 0);
        }
    }
    return 0;
}

void __cdecl sscr_PopulateRowCache_4F4538(struct sscr_instance *instance)
{
    int slot;
    int row;
    int fieldLength;
    char *cursor;

    for ( slot = 0; slot < 500; ++slot )
    {
        if ( instance->rowCache[slot] )
        {
            insane_Memory_708658->Free_550477(instance->rowCache[slot], O_SCROLL_C_610E80, 420);
            instance->rowCache[slot] = 0;
        }
    }
    if ( !instance->dbHandle )
        instance->dbHandle = database_Open_504158(instance->dbPath, instance->dbFileName);
    if ( instance->dbHandle )
    {
        for ( row = instance->scrollPos;
              row < instance->visibleRows + instance->scrollPos && row < instance->totalRows;
              ++row )
        {
            database_SeekLine_504700(instance->dbHandle, row, 0);
            fieldLength = database_GetFieldLength_504EAF(instance->dbHandle, instance->displayFieldIndex);
            instance->rowCache[row - instance->scrollPos] =
                insane_Memory_708658->Alloc_55032D(fieldLength + 1, O_SCROLL_C_610EAC, 432);
            if ( instance->rowCache[row - instance->scrollPos] != 0 )
            {
                database_ReadField_504D91(instance->dbHandle,
                                          instance->rowCache[row - instance->scrollPos],
                                          fieldLength, instance->displayFieldIndex);
                for ( cursor = instance->rowCache[row - instance->scrollPos]; *cursor; ++cursor )
                {
                    if ( *cursor == 10 || *cursor == 13 )
                    {
                        *cursor = 0;
                        break;
                    }
                }
            }
        }
    }
}

int __cdecl sscr_Interpolate_4F4757(struct sscr_instance *instance, int progress, int forceRedraw)
{
    int result;
    int slideY;
    int slideX;
    unsigned char newAlpha;
    int newFlags;

    newFlags = ((instance->base.stateFlags & SOBJ_STATE_PRESSED) != 0 ? 2 : 0)
             | ((instance->base.stateFlags & SOBJ_STATE_SELECTED) != 0);
    newAlpha = (unsigned char)(((unsigned int)((instance->alphaEnd - instance->alphaStart) * progress) >> 16)
                               + (unsigned int)instance->alphaStart);
    slideX = instance->horizSlide - ((instance->horizSlide * progress) >> 16);
    slideY = instance->vertSlide - ((instance->vertSlide * progress) >> 16);
    if ( !instance->dirtyFlag
      || slideX != instance->offsetX
      || slideY != instance->offsetY
      || newAlpha != instance->alpha
      || (((instance->base.stateFlags & SOBJ_STATE_PRESSED) != 0 ? 2 : 0)
          | ((instance->base.stateFlags & SOBJ_STATE_SELECTED) != 0)) != (instance->prevFlags & 3)
      && (instance->base.stateFlags & 0xE00) == 0x600
      || forceRedraw )
    {
        dirtyrect_AddRect_50306E(
            instance->offsetX + instance->base.rect.x - instance->base.borderThickness - instance->base.borderSpacing,
            instance->offsetY + instance->base.rect.y - instance->base.borderThickness - instance->base.borderSpacing,
            instance->base.borderSpacing + instance->base.borderThickness
          + instance->base.borderSpacing + instance->base.borderThickness + instance->base.rect.width,
            instance->base.borderSpacing + instance->base.borderThickness
          + instance->base.borderSpacing + instance->base.borderThickness + instance->base.rect.height);
        dirtyrect_AddRect_50306E(
            slideX + instance->base.rect.x - instance->base.borderThickness - instance->base.borderSpacing,
            slideY + instance->base.rect.y - instance->base.borderThickness - instance->base.borderSpacing,
            instance->base.borderSpacing + instance->base.borderThickness
          + instance->base.borderSpacing + instance->base.borderThickness + instance->base.rect.width,
            instance->base.borderSpacing + instance->base.borderThickness
          + instance->base.borderSpacing + instance->base.borderThickness + instance->base.rect.height);
        instance->dirtyFlag = 1;
    }
    instance->alpha = newAlpha;
    instance->prevFlags = newFlags;
    instance->offsetX = slideX;
    result = (int)(intptr_t)instance;
    instance->offsetY = slideY;
    return result;
}

int __cdecl sscr_Render_4F499B(struct sscr_instance *instance,
                               struct insane_bitmap *bitmap, struct rect_xywh *clipRect)
{
    int ret = 0;
    struct rect_xywh clip;
    int row;
    int rowY;
    struct sscr_instance *self;
    int textColor;
    unsigned int fillColor;

    self = instance;
    clip.x = self->offsetX + self->base.rect.x - self->base.borderSpacing - self->base.borderThickness;
    clip.y = self->offsetY + self->base.rect.y - self->base.borderSpacing - self->base.borderThickness;
    clip.width = self->base.rect.width + 2 * (self->base.borderThickness + self->base.borderSpacing);
    clip.height = self->base.rect.height + 2 * (self->base.borderThickness + self->base.borderSpacing);
    if ( !clipRect || (ret = rect_IntersectRect_5507E3(&clip, &clip, clipRect)) == 0 )
    {
        sobj_DrawBackground_4F09A7(
            &self->base, bitmap, &clip,
            self->offsetX + self->base.rect.x,
            self->offsetY + self->base.rect.y,
            self->base.rect.width, self->base.rect.height,
            (int)((((self->base.backColor >> 24) & 0xFF) * (unsigned int)self->alpha) >> 8));
        sobj_DrawFrame_4F0C44(
            &self->base, bitmap, &clip,
            self->offsetX + self->base.rect.x,
            self->offsetY + self->base.rect.y,
            self->base.rect.width, self->base.rect.height,
            (int)((((self->base.borderColor >> 24) & 0xFF) * (unsigned int)self->alpha) >> 8));
        self->contentRect.x += self->offsetX;
        self->contentRect.y += self->offsetY;
        rect_IntersectRect_5507E3(&clip, &clip, &self->contentRect);
        rowY = self->contentRect.y;
        for ( row = 0; row < 500 && self->rowCache[row]; ++row )
        {
            if ( row + self->scrollPos != self->selectedItem || (self->displayFlags & 0x10) != 0 )
            {
                textColor = (int)((((unsigned int)self->alpha & 0xFF) << 24) | (self->base.foreColor & 0xFFFFFF));
                fillColor = self->base.backColor;
            }
            else
            {
                textColor = (int)((((unsigned int)self->alpha & 0xFF) << 24) | (self->selectedTextColor & 0xFFFFFF));
                if ( (self->displayFlags & 0x20) != 0 )
                {
                    fillColor = self->base.backColor;
                }
                else
                {
                    fillColor = self->selectedFillColor;
                    bitmap_FillRect_530830(bitmap, &clip,
                                           self->contentRect.x, rowY,
                                           self->contentRect.width, self->rowHeight, fillColor);
                }
            }
            if ( (self->displayFlags & 1) != 0 )
            {
                insane_Text_70862C->DrawText_554350(
                    (struct text_font *)-1, bitmap, &clip,
                    self->contentRect.width + self->contentRect.x,
                    self->lineSpacing / 2 + rowY, textColor, (int)self->base.backColor,
                    2, 0, self->rowCache[row]);
            }
            else if ( (self->displayFlags & 2) != 0 )
            {
                insane_Text_70862C->DrawText_554350(
                    (struct text_font *)-1, bitmap, &clip,
                    self->contentRect.width / 2 + self->contentRect.x,
                    self->lineSpacing / 2 + rowY, textColor, (int)self->base.backColor,
                    1, 0, self->rowCache[row]);
            }
            else
            {
                insane_Text_70862C->DrawText_554350(
                    (struct text_font *)-1, bitmap, &clip,
                    self->contentRect.x,
                    self->lineSpacing / 2 + rowY, textColor, (int)self->base.backColor,
                    0, 0, self->rowCache[row]);
            }
            rowY += self->rowHeight;
        }
        (void)fillColor;
        self->contentRect.x -= self->offsetX;
        ret = self->contentRect.y - self->offsetY;
        self->contentRect.y = ret;
        if ( self->scrollbar )
            insane_Gui_708640->InvalidateRect_566EE7(self->scrollbar, 0, 0);
    }
    return ret;
}

int __cdecl sscr_Modify_4F4E08(struct sscr_instance *instance)
{
    if ( instance->dbHandle )
    {
        database_Close_504529(instance->dbHandle);
        instance->dbHandle = 0;
    }
    swe_UpdateDatabasePath_5085A3(instance->dbPath, instance->dbFileName,
                                  &instance->selectedItem, &instance->displayFieldIndex);
    return sscr_Refresh_4F4042(instance, 1);
}

/* ------------------------------------------------------------------ */
/*  Editor: properties form + sub-forms + button callback.             */
/* ------------------------------------------------------------------ */

#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl sscr_EditProperties_4F4E7E(struct sscr_instance *instance)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

/* ------------------------------------------------------------------ */
/*  Property slots -- OnClick / SetProperty / GetProperty.             */
/* ------------------------------------------------------------------ */

int __cdecl sscr_OnClick_4F572B(struct sscr_instance *instance, int x, int y)
{
    int row;

    if ( rect_PointInRect_5508FB(&instance->contentRect, x, y) )
    {
        row = (y - instance->contentRect.y) / instance->rowHeight;
        if ( row >= 0 && row < instance->visibleRows && row + instance->scrollPos < instance->totalRows )
        {
            instance->selectedItem = row + instance->scrollPos;
            instance->dirtyFlag = 0;
        }
    }
    return 0;
}

int __cdecl sscr_SetProperty_4F57C0(struct sscr_instance *instance, int propId,
                                    char *param1, char *param2, int param3, int param4)
{
    int scrollToBottom;
    int newScrollPos;
    int rowLow;
    int newSelected;
    int oldScrollPos;
    int param1AsInt = (int)(intptr_t)param1;

    if ( propId <= 256 )
    {
        switch ( propId )
        {
            case 256:
                if ( instance->selectedItem != param1AsInt )
                {
                    oldScrollPos = instance->scrollPos;
                    if ( param1AsInt <= instance->totalRows - 1 )
                    {
                        if ( param1AsInt >= -1 )
                            rowLow = param1AsInt;
                        else
                            rowLow = -1;
                        newSelected = rowLow;
                    }
                    else
                    {
                        newSelected = instance->totalRows - 1;
                    }
                    instance->selectedItem = newSelected;
                    if ( instance->selectedItem >= 0 )
                    {
                        if ( instance->scrollPos <= instance->selectedItem )
                        {
                            if ( instance->scrollPos >= instance->selectedItem - instance->visibleRows + 1 )
                                scrollToBottom = instance->scrollPos;
                            else
                                scrollToBottom = instance->selectedItem - instance->visibleRows + 1;
                            newScrollPos = scrollToBottom;
                        }
                        else
                        {
                            newScrollPos = instance->selectedItem;
                        }
                        instance->scrollPos = newScrollPos;
                    }
                    if ( oldScrollPos != instance->scrollPos )
                        sscr_PopulateRowCache_4F4538(instance);
                    if ( instance->scrollbar && instance->scrollbar->callback )
                    {
                        if ( instance->totalRows - instance->visibleRows >= 0 )
                            instance->scrollbar->callback(instance->scrollbar, 11, 15, 0,
                                                          (char *)(intptr_t)instance->scrollPos,
                                                          instance->totalRows - instance->visibleRows, 0, 0);
                        else
                            instance->scrollbar->callback(instance->scrollbar, 11, 15, 0,
                                                          (char *)(intptr_t)instance->scrollPos, 0, 0, 0);
                    }
                    instance->dirtyFlag = 0;
                }
                break;
            case 1:
                if ( strcmp(instance->dbPath, param1) || strcmp(instance->dbFileName, param2) )
                {
                    if ( instance->dbHandle )
                    {
                        database_Close_504529(instance->dbHandle);
                        instance->dbHandle = 0;
                    }
                    strcpy(instance->dbPath, param1);
                    strcpy(instance->dbFileName, param2);
                }
                instance->selectedItem = param3;
                instance->displayFieldIndex = param4;
                sscr_Refresh_4F4042(instance, 1);
                break;
            case 2:
                strcpy(instance->dbPath, sscr_str_EmptyDbPath_66AF94);
                strcpy(instance->dbFileName, sscr_str_EmptyDbFile_66AF98);
                instance->selectedItem = 0;
                instance->displayFieldIndex = 0;
                if ( instance->dbHandle )
                {
                    database_Close_504529(instance->dbHandle);
                    instance->dbHandle = 0;
                }
                sscr_Refresh_4F4042(instance, 1);
                break;
            case 4:
                instance->scrollPos = param1AsInt;
                sscr_PopulateRowCache_4F4538(instance);
                instance->dirtyFlag = 0;
                break;
        }
    }
    return 0;
}

int __cdecl sscr_GetProperty_4F5B1B(struct sscr_instance *instance, int propId, int *out1, char *out2)
{
    if ( propId == 1 )
    {
        if ( out1 )
            strcpy((char *)out1, instance->dbPath);
        if ( out2 )
            strcpy(out2, instance->dbFileName);
    }
    else if ( propId == 4 )
    {
        if ( out1 )
            *out1 = instance->scrollPos;
    }
    else if ( propId == 256 && out1 )
    {
        *out1 = instance->selectedItem;
    }
    return 0;
}
