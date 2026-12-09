/**
 * @file stxt.c
 * @brief STXT -- the TEXT SCROBJECT type driver (contracts are documented in stxt.h).
 *
 * Original: O_Text.c
 */

#include <stdint.h>  /* intptr_t */
#include <stdio.h>   /* sscanf */
#include <string.h>  /* memset, strcmp, strlen, strcat */

#include "stxt/stxt.h"
#include "gui/gui.h"         /* gui_form_def / gui_form_control (editor form tables) */
#include "swe/sobj.h"        /* sobj_DrawBackground / sobj_DrawFrame */
#include "slnk/links.h"      /* slnk_AllocUniqueId / slnk_FreeUniqueId / slnk_FreeAllLinks */
#include "database/database.h" /* database_Open / Close / SeekLine / GetFieldLength / ReadField */
#include "lecshare/log.h"    /* lec_LogMessage */
#include "insane/stdfile.h"   /* insane_File_708644 */
#include "str/str.h"      /* str_SkipTokens / str_TrimString */
#include "polyglot/polyglot.h" /* insane_Polyglot_708648->GetString */
#include "dirtyrect/dirtyrect.h"     /* dirtyrect_AddRectMerge */

/* ------------------------------------------------------------------ */
/*  String-literal constants (O_Text.c .rdata).                        */
/* ------------------------------------------------------------------ */

static char stxt_str_LECMODULE_61737C[] = "LECMODULE=swe_text";
static char stxt_str_SCROBJECT_617390[] = "SCROBJECT=text";
static char       stxt_str_SCROBJECT_unreg_6173A0[] = "SCROBJECT=text";    /* writable: UnregisterService strips in place */
static char       stxt_str_LECMODULE_unreg_6173B0[] = "LECMODULE=swe_text"; /* writable: UnregisterService strips in place */

static char TEXT_6173C8[] = "Text";
static char TEXT_SCREEN_OBJECT_SHORT_DESCRIPTION_6173D0[] = "Text Screen Object (Short description)";
static char TEXT_SCREEN_OBJECT_LONG_DESCRIPTION_6173F8[] = "Text Screen Object (Long description)";
static char TEXT_617420[] = "TEXT";
static char TEXT_617428[] = "Text";
static char aT_6173C4[] = "t";
static char stxt_str_Empty_6729B4[] = "";

static const char O_TEXT[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_text.c";

/* stxt_Load parse tokens. */
static const char S_TOKEN_6175B8[] = " %s";
static const char TEND_6175BC[]    = "TEND";
static const char CAN_T_ALLOCATE_MEMORY_FOR_TEXT_BUFFER_6175F8[] = "Can't allocate memory for text buffer";

/* stxt_Save serialization format strings (O_Text.c .rdata). */
static const char asc_617620[]   = "\t";                          /* per-level indent unit */
static const char S_TEXT_617624[] = "%sTEXT\n";
static const char S__LD__LX__LX__D__D__D__D_61762C[] = "%s\t%ld %lx %lx %d %d %d %d\n";
static const char S__D__D__D__D__D_617648[] = "%s\t%d %d %d %d %d\n";
static const char S__S_61765C[]  = "%s\t%s\n";
static const char S__S_617664[]  = "%s\t%s\n";
static const char S__D__D_61766C[] = "%s\t%d %d\n";
static const char S_TSTART_617678[] = "%s   TSTART\n";
static const char asc_617688[]   = "\n";                          /* trailing-newline probe */
static const char asc_61768C[]   = "\n";
static const char asc_617690[]   = "\n";
static const char S_TEND_617694[] = "%s   TEND\n";

/* Shared line scratch (Load/Save). The original TempToken is a 1-byte
   .data global that the " %s" scan overruns into adjacent storage; the
   port sizes it to the line buffer so the first-token scan is in-bounds. */
char stxt_LineBuffer_670278[5000];
char stxt_TempToken_671600[5000];

/* {80 80 FF FF} / {00 FF FF FF} little-endian -- default link and link-highlight colours. */
static const int stxt_DefaultLinkColor_617374 = (int)0xFFFF8080u;
static const int stxt_DefaultLinkHighlightColor_617378 = (int)0xFFFFFF00u;

/* ------------------------------------------------------------------ */
/*  Deferred externals.                                                */
/* ------------------------------------------------------------------ */

/* game_ForceFrameUpdate_4EAF35 (game.lib, game_roguepc.c): one editor frame
 * without input polling, reached from the scrollbar callback. stxt sits below
 * game.lib, so it is declared here and resolved at the final link. */
extern int __cdecl game_ForceFrameUpdate_4EAF35(void);

/* game_GetTime_4EC133 is game.lib's GetTime builtin (returns
 * game_State.elapsedTimeMs, the frame clock sobj_Interpolate compares against).
 * stxt sits below game.lib, so it is declared here and resolved at the exe link
 * -- the faithful reverse edge used to timestamp a text slide's startTime
 * (startTime = delay + GetTime()). A local return-0 stub pinned startTime near
 * zero while the clock was already 100000 on skip-to-end view loads, snapping
 * the slide to its end. The unit tests (and the former editor swe.dll) supply
 * their own definition. */
extern int game_GetTime_4EC133(void);

/* swe_UpdateDatabasePath_5085A3 (editor Modify, db-mode only) lives in
 * game.lib; swe and database sit below it, so it is declared here and resolved
 * at the exe link -- the same reverse edge sscr.lib and database.c use. The
 * unit tests supply their own definition. */
extern int swe_UpdateDatabasePath_5085A3(char *basePath, char *fileName, int *line, int *field);

/* In-place byte-lane writes (mirror the decompiler LOBYTE/BYTE1 assignment: set
   only the named byte, preserve the others). */
#define STXT_SET_LOBYTE(x, v) ((x) = (int)(((unsigned)(x) & ~0xFFu) | ((unsigned)(v) & 0xFFu)))
#define STXT_SET_BYTE1(x, v)  ((x) = (int)(((unsigned)(x) & ~0xFF00u) | (((unsigned)(v) << 8) & 0xFF00u)))

/* Byte-extraction helpers (mirror the decompiler LOBYTE/BYTE1/BYTE2/HIBYTE). */
#define STXT_HIBYTE(x) (((unsigned int)(x) >> 24) & 0xFF)
#define STXT_BYTE2(x)  (((unsigned int)(x) >> 16) & 0xFF)
#define STXT_BYTE1(x)  (((unsigned int)(x) >> 8) & 0xFF)

/* ------------------------------------------------------------------ */
/*  Module globals.                                                    */
/* ------------------------------------------------------------------ */

struct lec_share     *stxt_Share_672988;
void                 *stxt_Config_672990;

struct lec_module_vtable stxt_ModuleVtable_617318 = {
    &stxt_Init_4FC5E0,
    &stxt_Shutdown_4FC621,
    &stxt_Startup_4FC647,
    &stxt_Cleanup_4FC64E,
};

/* The slots take the generic struct sobj_instance; each entry whose definition
 * takes this driver's own instance type (or a narrower argument list / void
 * return) is cast to the slot type. Arguments are passed on the cdecl stack, so
 * the call is unchanged. */
struct scrobject_vtable stxt_ObjectVtable_617328 = {
    &stxt_Query_4FC653,
    (int (__cdecl *)(void **))&stxt_Create_4FC6B8,
    (int (__cdecl *)(void **))&stxt_Destroy_4FC796,
    (int (__cdecl *)(void *, struct sobj_instance *))&stxt_Load_4FC91D,
    (int (__cdecl *)(void *, struct sobj_instance *, int))&stxt_Save_4FCCC9,
    &stxt_ObjCleanup_4FCEF9,
    &stxt_Finalize_4FCF03,
    (void (__cdecl *)(struct sobj_instance *))&stxt_PostLoad_4FCF08,
    (int (__cdecl *)(struct sobj_instance *, int))&stxt_Refresh_4FCF16,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&stxt_Interpolate_4FD52A,
    (int (__cdecl *)(struct sobj_instance *, struct insane_bitmap *, struct rect_xywh *, int, int))&stxt_Render_4FD870,
    (int (__cdecl *)(struct sobj_instance *))&stxt_Modify_4FE063,
    (int (__cdecl *)(struct sobj_instance *))&stxt_EditProperties_4FE135,
    (int (__cdecl *)(struct sobj_instance *))&stxt_ImportFile_4FEC86,
    (void (__cdecl *)(struct sobj_instance *))&stxt_Export_4FEC8B,
    (int (__cdecl *)(struct sobj_instance *, int, int *, int *, int, int, int))&stxt_DragOverride_4FEC90,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&stxt_OnClick_4FEC97,
    (int (__cdecl *)(struct sobj_instance *, int, char *, char *, int, int))&stxt_SetProperty_4FEC9E,
    (int (__cdecl *)(struct sobj_instance *, int, void *, void *, void *, void *))&stxt_GetProperty_4FF076,
};

/* ------------------------------------------------------------------ */
/*  Editor form tables (O_Text.c static .data).                        */
/*                                                                     */
/*  The three property dialogs (EditProperties / EditAppearance /      */
/*  EditAnimation) do not build their gui_form_control rows in code --  */
/*  the rows are these static initializers. Each editor fn only points  */
/*  the editable rows' valuePtr at locals, sets userCallback, calls     */
/*  FormDialog, then reads the locals back on an OK result.             */
/* ------------------------------------------------------------------ */

                  /* empty fallback text */

/* Editor sub-form helpers (internal -- not scrobject_vtable slots). */

/* ------------------------------------------------------------------ */
/*  Module init / lifecycle.                                           */
/* ------------------------------------------------------------------ */

int __cdecl stxt_Init_4FC5E0(struct lec_share *share, void *param)
{
    stxt_Share_672988 = share;
    stxt_Config_672990 = param;
    share->RegisterService_50BB16(stxt_str_LECMODULE_61737C, &stxt_ModuleVtable_617318);
    stxt_Share_672988->RegisterService_50BB16(stxt_str_SCROBJECT_617390, &stxt_ObjectVtable_617328);
    return 0;
}

int stxt_Shutdown_4FC621(void)
{
    stxt_Share_672988->UnregisterService_50BBDE(stxt_str_SCROBJECT_unreg_6173A0);
    return stxt_Share_672988->UnregisterService_50BBDE(stxt_str_LECMODULE_unreg_6173B0);
}

int stxt_Startup_4FC647(void)
{
    return 0;
}

void stxt_Cleanup_4FC64E(void)
{
    /* no-op */
}

/* ------------------------------------------------------------------ */
/*  Query / Create / Destroy.                                          */
/* ------------------------------------------------------------------ */

char *__cdecl stxt_Query_4FC653(int cmd)
{
    char *result;

    switch (cmd)
    {
        case 0:  result = TEXT_6173C8; break;
        case 1:  result = TEXT_SCREEN_OBJECT_SHORT_DESCRIPTION_6173D0; break;
        case 2:  result = TEXT_SCREEN_OBJECT_LONG_DESCRIPTION_6173F8; break;
        case 3:  result = TEXT_617420; break;
        case 4:  result = TEXT_617428; break;
        case 5:  result = aT_6173C4; break;
        default: result = stxt_str_Empty_6729B4; break;
    }
    return result;
}

int __cdecl stxt_Create_4FC6B8(struct stxt_instance **outInstance)
{
    struct stxt_instance *instance;

    *outInstance = (struct stxt_instance *)insane_Memory_708658->Alloc_55032D(900, O_TEXT, 183);
    if (*outInstance == 0)
        return (*outInstance != 0) - 1;
    instance = *outInstance;
    memset(*outInstance, 0, 900);
    instance->linkColor = stxt_DefaultLinkColor_617374;
    instance->linkHighlightColor = stxt_DefaultLinkHighlightColor_617378;
    instance->uniqueId = slnk_AllocUniqueId_4F1E90();
    instance->paddingRight = 5;
    instance->paddingLeft = 5;
    instance->paddingBottom = 5;
    instance->paddingTop = 5;
    instance->alphaEnd = 255;
    instance->alphaStart = 255;
    return 0;
}

int __cdecl stxt_Destroy_4FC796(struct stxt_instance **instanceHandle)
{
    int result;
    struct stxt_instance *text;

    text = *instanceHandle;
    if ((*instanceHandle)->uniqueId)
        slnk_FreeUniqueId_4F1EA7(text->uniqueId);
    if (!instanceHandle)
        return lec_LogMessage_550950("%s line %d: Free Null handle.", O_TEXT, 214);
    if (!text)
        return lec_LogMessage_550950("%s line %d: Free Null object.", O_TEXT, 215);
    if (text->dbHandle)
        database_Close_504529(text->dbHandle);
    if (text->textBuffer1)
    {
        insane_Memory_708658->Free_550477(text->textBuffer1, O_TEXT, 218);
        text->textBuffer1 = 0;
    }
    if (text->textBuffer2)
    {
        insane_Memory_708658->Free_550477(text->textBuffer2, O_TEXT, 219);
        text->textBuffer2 = 0;
    }
    if (text->scrollbarWindow)
        insane_Gui_708640->DestroyWindow_566ABD(&text->scrollbarWindow);
    if (text->prevScrollbarWindow)
        insane_Gui_708640->DestroyWindow_566ABD(&text->prevScrollbarWindow);
    if (*instanceHandle)
        insane_Memory_708658->Free_550477(*instanceHandle, O_TEXT, 223);
    result = (int)(intptr_t)instanceHandle;
    *instanceHandle = 0;
    return result;
}

/* ------------------------------------------------------------------ */
/*  Trivial lifecycle slots.                                           */
/* ------------------------------------------------------------------ */

void stxt_ObjCleanup_4FCEF9(void)
{
    slnk_FreeAllLinks_4F1A14();
}

void stxt_Finalize_4FCF03(void)
{
    /* no-op */
}

void __cdecl stxt_PostLoad_4FCF08(int instance)
{
    (void)instance;
}

void stxt_ImportFile_4FEC86(void)
{
    /* no-op */
}

void stxt_Export_4FEC8B(void)
{
    /* no-op */
}

int stxt_DragOverride_4FEC90(void)
{
    return 0;
}

int stxt_OnClick_4FEC97(void)
{
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Content path + editor -- STUBBED (ported in following slices).     */
/* ------------------------------------------------------------------ */

int __cdecl stxt_Load_4FC91D(void *fileHandle, struct stxt_instance *instance)
{
    char *textPathValue;
    char *textFileValue;
    int textStartPos;
    int textLength;

    insane_File_708644->ReadLine_51D467(fileHandle, stxt_LineBuffer_670278, 79);
    if (instance->textBuffer1)
    {
        insane_Memory_708658->Free_550477(instance->textBuffer1, O_TEXT, 251);
        instance->textBuffer1 = 0;
    }
    insane_File_708644->ReadLine_51D467(fileHandle, stxt_LineBuffer_670278, 199);
    sscanf(
        stxt_LineBuffer_670278,
        "%ld %lx %lx %d %d %d %d",
        &instance->displayFlags,
        &instance->linkColor,
        &instance->linkHighlightColor,
        &instance->paddingTop,
        &instance->paddingBottom,
        &instance->paddingLeft,
        &instance->paddingRight);
    insane_File_708644->ReadLine_51D467(fileHandle, stxt_LineBuffer_670278, 79);
    sscanf(
        stxt_LineBuffer_670278,
        "%d %d %d %d %d",
        &instance->horizSlide,
        &instance->vertSlide,
        &instance->alphaStart,
        &instance->alphaEnd,
        &instance->fontId);
    if (!instance->alphaStart && !instance->alphaEnd)
    {
        instance->alphaEnd = 255;
        instance->alphaStart = 255;
    }
    insane_File_708644->ReadLine_51D467(fileHandle, stxt_LineBuffer_670278, 79);
    textPathValue = str_SkipTokens_505307(stxt_LineBuffer_670278, 0);
    str_TrimString_505220(instance->textPath, textPathValue);
    insane_File_708644->ReadLine_51D467(fileHandle, stxt_LineBuffer_670278, 79);
    textFileValue = str_SkipTokens_505307(stxt_LineBuffer_670278, 0);
    str_TrimString_505220(instance->textFile, textFileValue);
    insane_File_708644->ReadLine_51D467(fileHandle, stxt_LineBuffer_670278, 79);
    sscanf(stxt_LineBuffer_670278, "%d %d", &instance->dbLine, &instance->dbField);
    insane_File_708644->ReadLine_51D467(fileHandle, stxt_LineBuffer_670278, 199);
    textLength = 0;
    textStartPos = insane_File_708644->Tell_51D3C5(fileHandle);
    while (insane_File_708644->ReadLine_51D467(fileHandle, stxt_LineBuffer_670278, 4999))
    {
        stxt_TempToken_671600[0] = 0;
        sscanf(stxt_LineBuffer_670278, S_TOKEN_6175B8, stxt_TempToken_671600);
        if (!strcmp(TEND_6175BC, stxt_TempToken_671600))
            break;
        textLength += (int)strlen(stxt_LineBuffer_670278);
    }
    instance->textBuffer1 = insane_Memory_708658->Alloc_55032D(textLength + 1, O_TEXT, 322);
    if (instance->textBuffer1 != 0)
    {
        insane_File_708644->Seek_51D3DA(fileHandle, textStartPos, 0);
        *(char *)instance->textBuffer1 = 0;
        while (insane_File_708644->ReadLine_51D467(fileHandle, stxt_LineBuffer_670278, 4999))
        {
            stxt_TempToken_671600[0] = 0;
            sscanf(stxt_LineBuffer_670278, S_TOKEN_6175B8, stxt_TempToken_671600);
            if (!strcmp(TEND_6175BC, stxt_TempToken_671600))
                break;
            strcat((char *)instance->textBuffer1, stxt_LineBuffer_670278);
        }
        return 0;
    }
    else
    {
        insane_File_708644->ReadLine_51D467(fileHandle, stxt_LineBuffer_670278, 79);
        lec_LogMessage_550950((char *)CAN_T_ALLOCATE_MEMORY_FOR_TEXT_BUFFER_6175F8);
        return -1;
    }
}

int __cdecl stxt_Save_4FCCC9(void *fileHandle, struct stxt_instance *instance, int indentLevel)
{
    char *textEnd;
    size_t suffixLen;
    size_t textLen;
    int i;
    char indent[80];

    indent[0] = 0;
    for (i = 0; i < indentLevel; ++i)
        strcat(indent, asc_617620);
    insane_File_708644->Printf_51D50C(fileHandle, (char *)S_TEXT_617624, indent);
    insane_File_708644->Printf_51D50C(
        fileHandle,
        (char *)S__LD__LX__LX__D__D__D__D_61762C,
        indent,
        instance->displayFlags,
        instance->linkColor,
        instance->linkHighlightColor,
        instance->paddingTop,
        instance->paddingBottom,
        instance->paddingLeft,
        instance->paddingRight);
    insane_File_708644->Printf_51D50C(
        fileHandle,
        (char *)S__D__D__D__D__D_617648,
        indent,
        instance->horizSlide,
        instance->vertSlide,
        instance->alphaStart,
        instance->alphaEnd,
        instance->fontId);
    insane_File_708644->Printf_51D50C(fileHandle, (char *)S__S_61765C, indent, instance->textPath);
    insane_File_708644->Printf_51D50C(fileHandle, (char *)S__S_617664, indent, instance->textFile);
    insane_File_708644->Printf_51D50C(fileHandle, (char *)S__D__D_61766C, indent, instance->dbLine, instance->dbField);
    insane_File_708644->Printf_51D50C(fileHandle, (char *)S_TSTART_617678, indent);
    if (instance->textBuffer1)
    {
        textLen = strlen((char *)instance->textBuffer1);
        if (textLen)
        {
            insane_File_708644->Write_51D3A9(fileHandle, instance->textBuffer1, (unsigned int)textLen);
            textEnd = (char *)instance->textBuffer1 + textLen;
            suffixLen = strlen(asc_61768C);
            if (strcmp(&textEnd[-(intptr_t)suffixLen], asc_617688))
                insane_File_708644->Printf_51D50C(fileHandle, (char *)asc_617690);
        }
    }
    insane_File_708644->Printf_51D50C(fileHandle, (char *)S_TEND_617694, indent);
    return 0;
}

int __cdecl stxt_Refresh_4FCF16(struct stxt_instance *text)
{
    size_t textLen;
    int result;
    char *cursor;
    char *resolvedText;
    int fieldLen;
    int afterText;

    afterText = 0;
    if (text->textBuffer2)
    {
        insane_Memory_708658->Free_550477(text->textBuffer2, O_TEXT, 501);
        text->textBuffer2 = 0;
    }
    text->textSkipOffset = 0;
    if ((text->displayFlags & 0x80) != 0)
    {
        if (!text->dbHandle)
            text->dbHandle = database_Open_504158(text->textPath, text->textFile);
        if (text->dbHandle)
        {
            database_SeekLine_504700(text->dbHandle, text->dbLine, 0);
            fieldLen = database_GetFieldLength_504EAF(text->dbHandle, text->dbField);
            text->textBuffer2 = insane_Memory_708658->Alloc_55032D(fieldLen + 5, O_TEXT, 520);
            if (text->textBuffer2 != 0)
            {
                char *b2 = (char *)text->textBuffer2;
                database_ReadField_504D91(text->dbHandle, b2 + 4, fieldLen, text->dbField);
                while (b2[text->textSkipOffset + 4] == 36)
                {
                    ++text->textSkipOffset;
                    while (b2[text->textSkipOffset + 4]
                           && b2[text->textSkipOffset + 4] != 10
                           && b2[text->textSkipOffset + 4] != 13)
                        ++text->textSkipOffset;
                    while (b2[text->textSkipOffset + 4] == 10
                           || b2[text->textSkipOffset + 4] == 13)
                        ++text->textSkipOffset;
                }
                b2[text->textSkipOffset] = 94;
                b2[text->textSkipOffset + 1] = 102;
                b2[text->textSkipOffset + 2] = (char)(text->fontId / 10 + 48);
                b2[text->textSkipOffset + 3] = (char)(text->fontId % 10 + 48);
            }
        }
    }
    else if (text->textBuffer1)
    {
        resolvedText = (char *)insane_Polyglot_708648->GetString_5511FD(0, (const char *)text->textBuffer1);
        textLen = strlen(resolvedText);
        text->textBuffer2 = insane_Memory_708658->Alloc_55032D((int)textLen + 5, O_TEXT, 558);
        if (text->textBuffer2 != 0)
        {
            sprintf((char *)text->textBuffer2, "^f%02d", text->fontId);
            strcpy((char *)text->textBuffer2 + 4, resolvedText);
        }
    }
    if (text->textBuffer2)
    {
        if (text->prevScrollbarWindow)
            insane_Gui_708640->DestroyWindow_566ABD(&text->prevScrollbarWindow);
        if (text->scrollbarWindow)
            text->prevScrollbarWindow = text->scrollbarWindow;
        text->scrollbarWindow = 0;
        if ((text->displayFlags & 4) != 0)
        {
            for (cursor = (char *)text->textBuffer2 + text->textSkipOffset; *cursor; ++cursor)
            {
                if ((*cursor == 10 || *cursor == 13) && (unsigned char)cursor[1] > 0x20u)
                    *cursor = afterText ? 32 : 13;
                if ((cursor[1] != 10 || *cursor != 13) && (cursor[1] == 13 || cursor[1] == 10))
                    afterText = (unsigned char)*cursor > 0x20u;
            }
        }
        if (text->uniqueId)
            slnk_FreeUniqueId_4F1EA7(text->uniqueId);
        slnk_ParseTextLinks_4F1AAE(
            (char *)text->textBuffer2 + text->textSkipOffset,
            *(struct hal_color_rgba *)&text->linkColor,
            *(struct hal_color_rgba *)&text->linkHighlightColor,
            text->uniqueId,
            (int)(intptr_t)text);
    }
    text->scrollOffset = 0;
    text->contentRect = text->base.rect;
    text->contentRect.x += text->paddingLeft;
    text->contentRect.y += text->paddingTop;
    text->contentRect.width -= text->paddingRight + text->paddingLeft;
    text->contentRect.height -= text->paddingBottom + text->paddingTop;
    result = (int)(intptr_t)text;
    if ((text->displayFlags & 8) != 0)
    {
        text->contentRect.width -= 20;
        result = text->displayFlags & 0x20;
        if (result)
        {
            result = (int)(intptr_t)text;
            text->contentRect.x += 20;
        }
    }
    text->hasBeenDrawn = 0;
    return result;
}

int __cdecl stxt_Interpolate_4FD52A(struct stxt_instance *text, int t, int forceRedraw)
{
    int result;
    int slideY;
    int slideX;
    int linkHovered;
    unsigned char alpha;
    int outParam;
    int stateFlags;

    stateFlags = ((text->base.stateFlags & SOBJ_STATE_PRESSED) != 0 ? 2 : 0) | ((text->base.stateFlags & SOBJ_STATE_SELECTED) != 0);
    alpha = (unsigned char)(((text->alphaEnd - text->alphaStart) * t >> 16) + text->alphaStart);
    linkHovered = text->uniqueId == slnk_GetCurrentLinkId_4F220A(&outParam);
    slideX = text->horizSlide - (text->horizSlide * t >> 16);
    slideY = text->vertSlide - (text->vertSlide * t >> 16);
    if (!text->hasBeenDrawn
        || alpha != text->cachedAlpha
        || slideX != text->cachedSlideX
        || slideY != text->cachedSlideY
        || (stateFlags & 3) != (text->cachedFlags & 3)
               && ((text->base.stateFlags & 0xE00) == 0x600 || (text->base.stateFlags & 0xE00) == 0x800)
        || (stateFlags & 1) != (text->cachedFlags & 1) && (text->displayFlags & 0x400) != 0
        || linkHovered != text->linkActive
        || (linkHovered && outParam)
        || forceRedraw
        || (unsigned int)text->cachedVisibility != (text->base.stateFlags & SOBJ_STATE_HIDDEN))
    {
        if ((text->base.stateFlags & SOBJ_STATE_HIDDEN) != 0 && text->scrollbarWindow)
            insane_Gui_708640->DestroyWindow_566ABD(&text->scrollbarWindow);
        if ((unsigned int)text->cachedVisibility != (text->base.stateFlags & SOBJ_STATE_HIDDEN))
        {
            if (text->uniqueId)
                slnk_FreeLinksForId_4F1F87(text->uniqueId);
            text->cachedVisibility = text->base.stateFlags & SOBJ_STATE_HIDDEN;
        }
        dirtyrect_AddRectMerge_50309C(&text->dirtyRect);
        text->dirtyRect.x = slideX + text->base.rect.x - text->base.borderThickness - text->base.borderSpacing;
        text->dirtyRect.y = slideY + text->base.rect.y - text->base.borderThickness - text->base.borderSpacing;
        text->dirtyRect.width = ((text->displayFlags & 0x18) != 0 ? 0xF : 0)
                              + text->base.borderSpacing
                              + text->base.borderThickness
                              + text->base.borderSpacing
                              + text->base.borderThickness
                              + text->base.rect.width;
        text->dirtyRect.height = text->base.borderSpacing
                               + text->base.borderThickness
                               + text->base.borderSpacing
                               + text->base.borderThickness
                               + text->base.rect.height;
        dirtyrect_AddRectMerge_50309C(&text->dirtyRect);
        text->linkActive = linkHovered;
        text->hasBeenDrawn = 1;
    }
    text->cachedAlpha = alpha;
    text->cachedFlags = stateFlags;
    result = slideX;
    text->cachedSlideX = slideX;
    text->cachedSlideY = slideY;
    return result;
}

int __cdecl stxt_ScrollCallback_4FDFED(struct gui_window *scrollbar, int msg,
                                       int submsg, struct stxt_instance *text, int scrollPos)
{
    (void)scrollbar;
    if (msg == 5)
    {
        text->hasBeenDrawn = 0;
        text->scrollOffset = scrollPos;
        if (submsg == 7 || submsg == 31 || submsg == 32)
            game_ForceFrameUpdate_4EAF35();
        if (text->uniqueId)
        {
            text->cachedVisibility = -1;
            slnk_FreeLinksForId_4F1F87(text->uniqueId);
        }
    }
    return 0;
}

int __cdecl stxt_Render_4FD870(struct stxt_instance *text, struct insane_bitmap *bitmap,
                               struct rect_xywh *clipRect, int editColor, int addDirtyRect)
{
    int result;
    int v5;
    int v6;
    int barX;
    int barY;
    int barHeight;
    int scrollMax;
    int scrollTotal;
    char *textSrc;
    int textY;
    int textX;
    int drawFlags;
    unsigned int textColor;
    int pressOffsetY;
    int pressOffsetX;
    struct rect_xywh drawRect;
    struct stxt_instance *objInstance;
    int textExtent;
    char *drawText;

    (void)editColor;
    (void)addDirtyRect;

    objInstance = text;
    if (text->textBuffer2)
        textSrc = (char *)objInstance->textBuffer2 + objInstance->textSkipOffset;
    else
        textSrc = (char *)objInstance->textBuffer1;
    drawText = textSrc;
    pressOffsetX = 0;
    pressOffsetY = 0;
    if ((objInstance->base.stateFlags & 0xE00) == 0x600 && (objInstance->base.stateFlags & SOBJ_STATE_PRESSED) != 0)
    {
        pressOffsetX = 1;
        pressOffsetY = 1;
    }
    /* The border rect (the original computes this inside the if-condition;
       hoisted so it is always valid even when clipRect is NULL). */
    drawRect.x = objInstance->cachedSlideX + objInstance->base.rect.x
          - objInstance->base.borderSpacing - objInstance->base.borderThickness;
    drawRect.y = objInstance->cachedSlideY + objInstance->base.rect.y
          - objInstance->base.borderSpacing - objInstance->base.borderThickness;
    drawRect.width = objInstance->base.rect.width
              + 2 * (objInstance->base.borderThickness + objInstance->base.borderSpacing);
    drawRect.height = objInstance->base.rect.height
               + 2 * (objInstance->base.borderThickness + objInstance->base.borderSpacing);
    result = 0;
    if (clipRect)
        result = rect_IntersectRect_5507E3(&drawRect, &drawRect, clipRect);
    if (!clipRect || result == 0)
    {
        sobj_DrawBackground_4F09A7(
            &objInstance->base, bitmap, &drawRect,
            objInstance->cachedSlideX + objInstance->base.rect.x,
            objInstance->cachedSlideY + objInstance->base.rect.y,
            objInstance->base.rect.width, objInstance->base.rect.height,
            (int)((STXT_HIBYTE(objInstance->base.backColor) * (unsigned int)objInstance->cachedAlpha) >> 8));
        sobj_DrawFrame_4F0C44(
            &objInstance->base, bitmap, &drawRect,
            objInstance->cachedSlideX + objInstance->base.rect.x,
            objInstance->cachedSlideY + objInstance->base.rect.y,
            objInstance->base.rect.width, objInstance->base.rect.height,
            (int)((STXT_HIBYTE(objInstance->base.borderColor) * (unsigned int)objInstance->cachedAlpha) >> 8));
        objInstance->contentRect.x += objInstance->cachedSlideX;
        objInstance->contentRect.y += objInstance->cachedSlideY;
        rect_IntersectRect_5507E3(&drawRect, &drawRect, &objInstance->contentRect);
        textExtent = pressOffsetY + objInstance->contentRect.y - objInstance->scrollOffset;
        objInstance->textEndY = textExtent;
        if (drawText)
        {
            textColor = objInstance->base.foreColor;
            if ((objInstance->displayFlags & 0x400) != 0 && (objInstance->cachedFlags & 1) != 0)
                textColor = (unsigned int)objInstance->linkHighlightColor;
            if (((objInstance->base.stateFlags & 0xE00) == 0x600 || (objInstance->base.stateFlags & 0xE00) == 0x800)
                && (objInstance->base.stateFlags & SOBJ_STATE_SELECTED) != 0)
            {
                textColor = (unsigned int)(((-1 - ((255 - (int)STXT_BYTE2(textColor)) >> 1)) << 16)
                          | ((-1 - ((255 - (int)STXT_BYTE1(textColor)) >> 1)) << 8)
                          | (-1 - ((255 - (int)textColor) >> 1)))
                          | 0xFF000000u;
            }
            if (objInstance->cachedAlpha > 0)
            {
                textX = pressOffsetX + objInstance->contentRect.x;
                textY = pressOffsetY + objInstance->contentRect.y - objInstance->scrollOffset;
                drawFlags = 260;
                if ((objInstance->displayFlags & 1) != 0)
                {
                    textX += objInstance->contentRect.width;
                    drawFlags = 262;
                }
                else if ((objInstance->displayFlags & 2) != 0)
                {
                    textX += objInstance->contentRect.width / 2;
                    drawFlags = 261;
                }
                if ((objInstance->displayFlags & 0x100) != 0)
                {
                    textExtent = insane_Text_70862C->DrawText_554350((struct text_font *)-1, bitmap, &drawRect, 0, 0, 0, 0, drawFlags,
                                     &objInstance->contentRect, drawText);
                    textY += objInstance->contentRect.height - textExtent;
                }
                else if ((objInstance->displayFlags & 0x200) != 0)
                {
                    textExtent = insane_Text_70862C->DrawText_554350((struct text_font *)-1, bitmap, &drawRect, 0, 0, 0, 0, drawFlags,
                                     &objInstance->contentRect, drawText);
                    textY += (objInstance->contentRect.height - textExtent) / 2;
                }
                textExtent = insane_Text_70862C->DrawText_554350(
                    (struct text_font *)-1, bitmap, &drawRect, textX, textY,
                    (int)(((unsigned int)(unsigned char)objInstance->cachedAlpha << 24) | (textColor & 0xFFFFFF)),
                    (int)objInstance->base.backColor, drawFlags,
                    &objInstance->contentRect, drawText);
                objInstance->textEndY = textExtent;
                textExtent -= textY;
            }
        }
        objInstance->contentRect.x -= objInstance->cachedSlideX;
        result = (int)(intptr_t)objInstance;
        objInstance->contentRect.y -= objInstance->cachedSlideY;
        if (drawText)
        {
            if (!objInstance->scrollbarWindow
                && (((objInstance->displayFlags & 0x10) != 0 && textExtent > objInstance->contentRect.height)
                    || (objInstance->displayFlags & 8) != 0))
            {
                if (objInstance->contentRect.height <= textExtent)
                    scrollTotal = textExtent;
                else
                    scrollTotal = objInstance->contentRect.height;
                if (textExtent + 10 - objInstance->contentRect.height >= 0)
                    scrollMax = textExtent + 10 - objInstance->contentRect.height;
                else
                    scrollMax = 0;
                if ((objInstance->displayFlags & 8) != 0)
                    barHeight = objInstance->contentRect.height;
                else
                    barHeight = objInstance->base.rect.height;
                if ((objInstance->displayFlags & 8) != 0)
                    barY = objInstance->contentRect.y;
                else
                    barY = objInstance->base.rect.y;
                if ((objInstance->displayFlags & 8) != 0 && (objInstance->displayFlags & 0x20) != 0)
                {
                    barX = objInstance->paddingLeft + objInstance->base.rect.x;
                }
                else
                {
                    if ((objInstance->displayFlags & 8) != 0)
                    {
                        v6 = objInstance->base.rect.width + objInstance->base.rect.x
                           - objInstance->paddingRight - 15;
                    }
                    else
                    {
                        if ((objInstance->displayFlags & 0x20) != 0)
                            v5 = objInstance->base.rect.x - 15;
                        else
                            v5 = objInstance->base.rect.width + objInstance->base.rect.x;
                        v6 = v5;
                    }
                    barX = v6;
                }
                result = insane_Gui_708640->CreateScrollbar_55DA60(
                    &objInstance->scrollbarWindow, 41, 0, barX, barY, 15, barHeight,
                    (gui_wndproc)&stxt_ScrollCallback_4FDFED, (int)(intptr_t)objInstance, 0, 0,
                    objInstance->scrollOffset, scrollMax, objInstance->contentRect.height, scrollTotal, 10);
                if (objInstance->scrollbarWindow)
                    insane_Gui_708640->InvalidateRect_566EE7(objInstance->scrollbarWindow, 0, 0);
            }
            else
            {
                result = (int)(intptr_t)objInstance;
                if (objInstance->scrollbarWindow)
                    insane_Gui_708640->InvalidateRect_566EE7(objInstance->scrollbarWindow, &drawRect, 0);
            }
            if (objInstance->prevScrollbarWindow)
                return insane_Gui_708640->DestroyWindow_566ABD(&objInstance->prevScrollbarWindow);
        }
    }
    return result;
}

#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl stxt_Modify_4FE063(struct stxt_instance *text)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl stxt_EditProperties_4FE135(struct stxt_instance *text)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

int __cdecl stxt_SetProperty_4FEC9E(struct stxt_instance *text, int propId, char *param1, char *param2, int param3, int param4)
{
    size_t textLen;

    if (propId > 257)
    {
        if (propId == 268)
        {
            text->horizSlide = text->base.rect.x - (int)(intptr_t)param1;
            text->vertSlide = text->base.rect.y - (int)(intptr_t)param2;
            text->base.rect.x = (int)(intptr_t)param1;
            text->base.rect.y = (int)(intptr_t)param2;
            text->base.startTime = param3 + game_GetTime_4EC133();
            text->base.duration = param4;
            text->hasBeenDrawn = 0;
        }
    }
    else if (propId == 257)
    {
        stxt_Refresh_4FCF16(text);
    }
    else
    {
        switch (propId)
        {
            case 1:
                STXT_SET_LOBYTE(text->displayFlags, text->displayFlags | 0x80);
                if (param1 != text->textPath
                    && param2 != text->textFile
                    && (strcmp(text->textPath, param1) || strcmp(text->textFile, param2)))
                {
                    if (text->dbHandle)
                    {
                        database_Close_504529(text->dbHandle);
                        text->dbHandle = 0;
                    }
                    strcpy(text->textPath, param1);
                    strcpy(text->textFile, param2);
                }
                if (!text->dbHandle || text->dbLine != param3 || text->dbField != param4)
                {
                    text->dbLine = param3;
                    text->dbField = param4;
                    stxt_Refresh_4FCF16(text);
                }
                break;
            case 2:
                STXT_SET_LOBYTE(text->displayFlags, text->displayFlags & 0x7F);
                if (text->textBuffer1)
                {
                    insane_Memory_708658->Free_550477(text->textBuffer1, O_TEXT, 1275);
                    text->textBuffer1 = 0;
                }
                textLen = strlen(param1);
                text->textBuffer1 = insane_Memory_708658->Alloc_55032D((int)textLen + 1, O_TEXT, 1277);
                if (text->textBuffer1 != 0)
                    strcpy((char *)text->textBuffer1, param1);
                stxt_Refresh_4FCF16(text);
                break;
            case 3:
                text->alphaEnd = (int)(intptr_t)param1;
                text->hasBeenDrawn = 0;
                break;
            case 4:
                STXT_SET_LOBYTE(text->displayFlags, text->displayFlags & 0x7F);
                if (text->textBuffer1)
                {
                    insane_Memory_708658->Free_550477(text->textBuffer1, O_TEXT, 1291);
                    text->textBuffer1 = 0;
                }
                stxt_Refresh_4FCF16(text);
                break;
            case 5:
                text->hasBeenDrawn = 0;
                text->displayFlags &= ~3;
                if ((int)(intptr_t)param1 == 1)
                    text->displayFlags |= 2;
                else if ((int)(intptr_t)param1 == 2)
                    text->displayFlags |= 1;
                break;
            case 6:
                if (text->fontId != (int)(intptr_t)param1)
                {
                    text->hasBeenDrawn = 0;
                    text->fontId = (int)(intptr_t)param1;
                    stxt_Refresh_4FCF16(text);
                }
                break;
            default:
                return 0;
        }
    }
    return 0;
}

int __cdecl stxt_GetProperty_4FF076(struct stxt_instance *text, int propId, void *out1, void *out2, void *out3, void *out4)
{
    int alignment;

    switch (propId)
    {
        case 1:
            if (out1)
                *(char **)out1 = text->textPath;
            if (out2)
                *(char **)out2 = text->textFile;
            if (out3)
                *(int *)out3 = text->dbLine;
            if (out4)
                *(int *)out4 = text->dbField;
            break;
        case 2:
            if (out1)
                strcpy((char *)out1, (char *)text->textBuffer1);
            break;
        case 3:
            if (out1)
                *(int *)out1 = text->alphaEnd;
            break;
        case 4:
            if (out1)
                *(int *)out1 = text->textEndY - text->cachedSlideY;
            if (out2)
                *(int *)out2 = text->textEndY;
            break;
        case 5:
            if (out1)
            {
                if ((text->displayFlags & 2) != 0)
                    alignment = 1;
                else
                    alignment = (text->displayFlags & 1) != 0 ? 2 : 0;
                *(int *)out1 = alignment;
            }
            break;
        case 6:
            if (out1)
                *(int *)out1 = text->fontId;
            break;
        case 7:
            if (out1)
                *(void **)out1 = text->textBuffer2;
            break;
        default:
            return 0;
    }
    return 0;
}
