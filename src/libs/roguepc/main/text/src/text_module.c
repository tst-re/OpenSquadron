/**
 * @file text_module.c
 * @brief TEXT module -- LecShare lifecycle (Init / Startup / Cleanup /
 *        Shutdown / ParseConfig), the font-list service (LoadFontList /
 *        ClearFontList), the DBCS font loader and the two service vtables.
 *
 * Registers two LecShare services: @c LECMODULE=insane_text (lifecycle)
 * and @c TEXT=insane (the 9-slot @ref text_vtable that game code dispatches
 * font measurement + rendering through).
 *
 * Original source file: F:\btm\INSANE\source\TEXT\Text.c
 */

#include <stdarg.h>  /* va_list */
#include <stdint.h>
#include <string.h>  /* strcpy */

#include "insane/services.h"    /* struct text_vtable */
#include "list/list.h"          /* list_Insert / list_Unlink */
#include "resource/resource.h"  /* struct insane_resource_vtable */
#include "text/font.h"
#include "text/text_dbcs.h"     /* text_DBCSGlyphWidth_63A3B4 / Height_63A3B8 */

/* ------------------------------------------------------------------ */
/*  String-literal constants (Text.c .rdata).                          */
/* ------------------------------------------------------------------ */

static char LECMODULE_INSANE_TEXT_63A210[] = "LECMODULE=insane_text";
static char TEXT_EQ_INSANE_63A228[]        = "TEXT=insane";
static char       TEXT_EQ_INSANE_63A234[]        = "TEXT=insane";         /* writable: UnregisterService strips in place */
static char       LECMODULE_INSANE_TEXT_63A240[] = "LECMODULE=insane_text"; /* writable: UnregisterService strips in place */
static const char ANIMRES_RENDERER_63A258[]      = "ANIMRES.renderer";
static const char MEMORY_WORKSPACE_63A26C[]      = "MEMORY.workspace";
static const char RESOURCE_FOREIGNFONT_63A280[]  = "RESOURCE.foreignfont";
static const char TEXT_MODULE_CANNOT_ALLOCATE_ANIMRES_SERVICES_63A298[]  = "Text Module: Cannot allocate animres services.";
static const char TEXT_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_63A2C8[]   = "Text Module: Cannot allocate memory services.";
static const char TEXT_MODULE_CANNOT_ALLOCATE_RESOURCE_SERVICES_63A2F8[] = "Text Module: Cannot allocate resource services.";

/* ------------------------------------------------------------------ */
/*  Module globals.                                                    */
/* ------------------------------------------------------------------ */

/*
 * text_LanguageId_704226 is game_LevelState_704220.languageId (0x704226,
 * game/level_state.h). The game options save/restore (game_settings.c)
 * mirrors it into the saved settings block; text_LoadResource_48CA90 reads it
 * to pick the language.
 */

char                          text_FontPath_6CF9E8[100];
void                         *text_Config_6CFA4C;
struct insane_resource_vtable *text_ResourceService_6CFA50;
struct insane_resource_vtable *text_ResourceService2_6CFC68;

/* ------------------------------------------------------------------ */
/*  Vtables.                                                           */
/* ------------------------------------------------------------------ */

struct lec_module_vtable text_ModuleVtable_639BD0 = {
    &text_InitTextModule_5532F0,
    &text_Shutdown_5533C6,
    &text_Startup_5533EC,
    &text_Cleanup_5534CB,
};

struct text_vtable text_TextVtable_639BE0 = {
    &text_LoadFontList_55351D,
    &text_ClearFontList_553618,
    &text_MeasureWidthFull_55385E,
    &text_MeasureHeightFull_553EEA,
    &text_MeasureWidth_553878,
    &text_MeasureHeight_553F04,
    &text_DrawText_554350,
    &text_DrawTextf_5551CA,
    &text_DrawChar_554FFD,
};

/* ------------------------------------------------------------------ */
/*  Lifecycle.                                                          */
/* ------------------------------------------------------------------ */

int __cdecl text_InitTextModule_5532F0(struct lec_share *share, void *param)
{
    text_Share_6CF9E4 = share;
    text_Config_6CFA4C = param;
    share->RegisterService_50BB16(LECMODULE_INSANE_TEXT_63A210, &text_ModuleVtable_639BD0);
    text_Share_6CF9E4->RegisterService_50BB16(TEXT_EQ_INSANE_63A228, &text_TextVtable_639BE0);
    text_DBCSFontData_6CFC5C = 0;
    text_FontPath_6CF9E8[0] = 0;
    text_DBCSMode_639BC0 = -1;
    return 0;
}

int __cdecl text_ParseConfig_55334C(int key, ...)
{
    va_list argPtr;

    va_start(argPtr, key);
    while (key)
    {
        if (key != 1)
        {
            va_end(argPtr);
            return -1;
        }
        text_DBCSMode_639BC0 = va_arg(argPtr, int);
        strcpy(text_FontPath_6CF9E8, va_arg(argPtr, const char *));
        key = va_arg(argPtr, int);
    }
    va_end(argPtr);
    return 0;
}

int __cdecl text_Shutdown_5533C6(void)
{
    text_Share_6CF9E4->UnregisterService_50BBDE(TEXT_EQ_INSANE_63A234);
    return text_Share_6CF9E4->UnregisterService_50BBDE(LECMODULE_INSANE_TEXT_63A240);
}

int __cdecl text_Startup_5533EC(void)
{
    text_AnimResService_6CF9DC = (struct insane_animres_vtable *)text_Share_6CF9E4->GetService_50BC78(
                                     ANIMRES_RENDERER_63A258, text_Config_6CFA4C);
    text_MemoryService_6CF9D8 = (struct memory_buffers_vtable *)text_Share_6CF9E4->GetService_50BC78(
                                    MEMORY_WORKSPACE_63A26C, text_Config_6CFA4C);
    text_ResourceService_6CFA50 = (struct insane_resource_vtable *)text_Share_6CF9E4->GetService_50BC78(
                                      RESOURCE_FOREIGNFONT_63A280, text_Config_6CFA4C);
    if (text_AnimResService_6CF9DC)
    {
        if (text_MemoryService_6CF9D8)
        {
            if (text_ResourceService_6CFA50)
            {
                return text_LoadDBCSFont_555D50(
                    text_FontPath_6CF9E8,
                    text_DBCSMode_639BC0,
                    &text_DBCSFontData_6CFC5C,
                    &text_DBCSCharWidth_639BC4,
                    &text_DBCSCharHeight_639BC8,
                    text_ResourceService_6CFA50);
            }
            else
            {
                text_Share_6CF9E4->Printf_50C66C(TEXT_MODULE_CANNOT_ALLOCATE_RESOURCE_SERVICES_63A2F8);
                return -1;
            }
        }
        else
        {
            text_Share_6CF9E4->Printf_50C66C(TEXT_MODULE_CANNOT_ALLOCATE_MEMORY_SERVICES_63A2C8);
            return -1;
        }
    }
    else
    {
        text_Share_6CF9E4->Printf_50C66C(TEXT_MODULE_CANNOT_ALLOCATE_ANIMRES_SERVICES_63A298);
        return -1;
    }
}

void __cdecl text_Cleanup_5534CB(void)
{
    text_Share_6CF9E4->ReleaseService_50BDBD(text_AnimResService_6CF9DC);
    text_Share_6CF9E4->ReleaseService_50BDBD(text_MemoryService_6CF9D8);
    text_Share_6CF9E4->ReleaseService_50BDBD(text_ResourceService_6CFA50);
    if (text_DBCSFontData_6CFC5C)
        text_UnloadDBCSFont_555E23(&text_DBCSFontData_6CFC5C);
}

/* ------------------------------------------------------------------ */
/*  Font-list service.                                                 */
/* ------------------------------------------------------------------ */

int __cdecl text_LoadFontList_55351D(struct text_font **fontList, int count, char *firstFontPath, ...)
{
    struct text_font  *newFont;
    struct text_font **outFont;
    va_list            argPtr;
    int                status;
    int                fontIndex;

    status = 0;
    outFont = fontList;
    if (!fontList)
    {
        text_ClearFontList_553618(0);
        outFont = &text_DefaultFontList_6CFC60;
    }
    status = text_LoadFont_553682(outFont, firstFontPath, 0);
    if (!status)
    {
        va_start(argPtr, firstFontPath);
        for (fontIndex = 1; fontIndex < count; ++fontIndex)
        {
            /* status is overwritten for every font: only the last LoadFont
             * decides the rollback (original behaviour, kept). */
            status = text_LoadFont_553682(&newFont, va_arg(argPtr, char *), fontIndex);
            if (!status)
                list_Insert_550ABD(&newFont->node, &(*outFont)->node, 1);
        }
        va_end(argPtr);
        if (!status)
            return 0;
        while (1)
        {
            newFont = (struct text_font *)(*outFont)->node.next;
            if (newFont == *outFont)
                break;
            list_Unlink_550B29(&newFont->node);
            text_FreeFont_553803(&newFont);
        }
        text_FreeFont_553803(outFont);
    }
    return status;
}

void __cdecl text_ClearFontList_553618(struct text_font **fontList)
{
    struct text_font **fontPtr;
    struct text_font  *entry;

    fontPtr = fontList;
    if (!fontList)
        fontPtr = &text_DefaultFontList_6CFC60;
    if (*fontPtr)
    {
        while (1)
        {
            entry = (struct text_font *)(*fontPtr)->node.next;
            if (entry == *fontPtr)
                break;
            list_Unlink_550B29(&entry->node);
            text_FreeFont_553803(&entry);
        }
        text_FreeFont_553803(fontPtr);
    }
}

/* ------------------------------------------------------------------ */
/*  DBCS font lifecycle.                                               */
/* ------------------------------------------------------------------ */

int __cdecl text_LoadDBCSFont_555D50(char *fontPath, int dbcsMode, void **fontDataPtr,
                                     int *outWidth, int *outHeight,
                                     struct insane_resource_vtable *resourceService)
{
    int status;

    if (!fontPath || !*fontPath || dbcsMode < 0)
        return 0;
    text_ResourceService2_6CFC68 = resourceService;
    if (*fontDataPtr)
        text_ResourceService2_6CFC68->Free_551598(fontDataPtr);
    status = text_ResourceService2_6CFC68->Load_5514AD(fontDataPtr, 0, fontPath);
    if (!status)
    {
        if (!dbcsMode)
        {
            *outWidth = 16;
            *outHeight = 16;
        }
        if (dbcsMode == 1)
        {
            *outWidth = *((unsigned char *)*fontDataPtr + 2) + 1;
            *outHeight = *((unsigned char *)*fontDataPtr + 3);
        }
        if (dbcsMode == 2)
        {
            *outWidth = 17;
            *outHeight = 15;
        }
        text_DBCSGlyphWidth_63A3B4 = *outWidth;
        text_DBCSGlyphHeight_63A3B8 = *outHeight;
    }
    return status;
}

void __cdecl text_UnloadDBCSFont_555E23(void **fontDataPtr)
{
    if (*fontDataPtr)
        text_ResourceService2_6CFC68->Free_551598(fontDataPtr);
}
