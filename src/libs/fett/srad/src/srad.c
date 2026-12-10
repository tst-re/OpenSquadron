/**
 * @file srad.c
 * @brief SRAD -- the RADIO SCROBJECT type driver. The whole driver: the
 *        module-init + the 19-slot vtable, the metadata/lifecycle path
 *        (Query / Create / Destroy / Load / Save), the content path
 *        (Refresh / Interpolate / Render; Modify is a stub), the editor slot
 *        EditProperties (a stub in the playable build) and the OnClick /
 *        SetProperty / GetProperty slots.
 *
 * Original source file: Fett\source\O_radio.c
 */

#include <stdint.h>  /* intptr_t */
#include <stdio.h>   /* sscanf */
#include <string.h>  /* memset, strcpy, strcat, strlen, strcmp */

#include "srad/srad.h"
#include "lecshare/log.h"     /* lec_LogMessage_550950 */
#include "insane/memory.h"    /* insane_Memory_708658 */
#include "insane/stdfile.h"   /* insane_File_708644 */
#include "insane/services.h"  /* insane_Text_70862C, insane_Gui_708640 */
#include "rect/rect.h"        /* rect_IntersectRect_5507E3 */
#include "str/str.h"          /* str_SkipTokens_505307 / str_TrimString_505220 */
#include "dirtyrect/dirtyrect.h"    /* dirtyrect_AddRectMerge_50309C */
#include "swe/sobj.h"         /* sobj_DrawBackground_4F09A7 / sobj_DrawFrame_4F0C44 */

/* ------------------------------------------------------------------ */
/*  String-literal constants (O_radio.c .rdata).                       */
/* ------------------------------------------------------------------ */

static char LECMODULE_SWE_RADIO_614284[] = "LECMODULE=swe_radio";
static char SCROBJECT_RADIO_614298[]     = "SCROBJECT=radio";
static char SCROBJECT_RADIO_6142A8[]     = "SCROBJECT=radio";     /* writable: UnregisterService strips in place */
static char LECMODULE_SWE_RADIO_6142B8[] = "LECMODULE=swe_radio"; /* writable: UnregisterService strips in place */

static char aR[]            = "r";
static char RADIO_6142D0[]  = "Radio";
static char RADIO_SCREEN_OBJECT_SHORT_DESCRIPTION_6142D8[] = "Radio Screen Object (Short description)";
static char RADIO_SCREEN_OBJECT_LONG_DESCRIPTION_614300[]  = "Radio Screen Object (Long description)";
static char RADO_614328[]   = "RADO";
static char RADIO_614330[]  = "Radio";

static char O_RADIO_C_614338[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_radio.c";
static char O_RADIO_C_614360[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_radio.c";
static char O_RADIO_C_6143A8[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_radio.c";
static char O_RADIO_C_6143F0[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_radio.c";
static char O_RADIO_C_614418[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_radio.c";
static char O_RADIO_C_614440[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_radio.c";
static char O_RADIO_C_61447C[] = "D:\\Scoundrel\\Code\\Fett\\source\\O_radio.c";

static char ON_614258[]  = "On";
static char OFF_614270[] = "Off";

static const char S_614470[]    = " %s";   /* sscanf token format (counting pass) */
static const char TEND_614474[] = "TEND";
static const char S_6144A4[]    = " %s";   /* sscanf token format (copy pass)     */
static const char TEND_6144A8[] = "TEND";
static char CAN_T_ALLOCATE_MEMORY_FOR_RADIO_TEXT_BUFFER_6144B0[] =
    "Can't allocate memory for radio text buffer";
static const char BLANK_6144DC[] = " ";   /* one indent unit                  */
static const char BLANK_614528[] = "\n";  /* trailing-newline probe (subject) */
static const char BLANK_61452C[] = "\n";  /* trailing-newline probe (pattern) */
static char asc_614530[]         = "\n";

static char S_LD_LX_6144E0[]  = "%s   %ld %lx\n";
static char S_S_6144F0[]      = "%s   %s\n";
static char S_S_6144FC[]      = "%s   %s\n";
static char S_614508[]        = "%s   \n";
static char S_614510[]        = "%s   \n";
static char S_TSTART_614518[] = "%s   TSTART\n";
static char S_TEND_614534[]   = "%s   TEND\n";

/* Query default + the Modify "no script text yet" seed (.bss). */
static char srad_str_Empty_66EDE8[4];

/* ------------------------------------------------------------------ */
/*  Module globals (O_radio.c .data / .bss).                           */
/* ------------------------------------------------------------------ */

struct lec_share     *srad_Share_66C6B8;
void                 *srad_Config_66EDD0;

static char srad_TempToken_66C6C0[5000];      /* first token of a script line (TEND probe) */
static char srad_LineBuffer_66DA48[5000];     /* file read-line scratch                    */

/* Default ARGB text colours (.data). */
static unsigned int srad_DefaultTextColor_61424C     = 0xFFFFFFFFu;  /* opaque white */
static unsigned int srad_DefaultTextBackColor_614250 = 0xFF000000u;  /* opaque black */

/* ------------------------------------------------------------------ */
/*  Module and object vtables (O_radio.c .data).                       */
/* ------------------------------------------------------------------ */

struct lec_module_vtable srad_ModuleVtable_6141F0 = {
    &srad_Init_4F9BB0,
    &srad_Shutdown_4F9BF1,
    &srad_Startup_4F9C17,
    &srad_Cleanup_4F9C1E,
};

/* The slots take struct sobj_instance * and the full slot argument list; the
 * driver functions take struct srad_instance * and only the arguments they
 * read, so those entries are cast to the slot type (cdecl: the caller pops,
 * extra trailing arguments are harmless). */
struct scrobject_vtable srad_ObjectVtable_614200 = {
    &srad_Query_4F9C23,
    (int (__cdecl *)(void **))&srad_Create_4F9C88,
    (int (__cdecl *)(void **))&srad_Destroy_4F9D51,
    (int (__cdecl *)(void *, struct sobj_instance *))&srad_Load_4F9E13,
    (int (__cdecl *)(void *, struct sobj_instance *, int))&srad_Save_4FA0DD,
    &srad_ObjCleanup_4FA27B,
    &srad_Finalize_4FA280,
    (void (__cdecl *)(struct sobj_instance *))&srad_PostLoad_4FA285,
    (int (__cdecl *)(struct sobj_instance *, int))&srad_Refresh_4FA28A,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&srad_Interpolate_4FA5DF,
    (int (__cdecl *)(struct sobj_instance *, struct insane_bitmap *, struct rect_xywh *, int, int))&srad_Render_4FA683,
    (int (__cdecl *)(struct sobj_instance *))&srad_Modify_4FA944,
    (int (__cdecl *)(struct sobj_instance *))&srad_EditProperties_4FA9A8,
    (int (__cdecl *)(struct sobj_instance *))&srad_ImportFile_4FAD1D,
    (void (__cdecl *)(struct sobj_instance *))&srad_Export_4FAD22,
    (int (__cdecl *)(struct sobj_instance *, int, int *, int *, int, int, int))&srad_DragOverride_4FAD27,
    (int (__cdecl *)(struct sobj_instance *, int, int, int))&srad_OnClick_4FAD2E,
    (int (__cdecl *)(struct sobj_instance *, int, char *, char *, int, int))&srad_SetProperty_4FADE4,
    (int (__cdecl *)(struct sobj_instance *, int, void *, void *, void *, void *))&srad_GetProperty_4FAE1B,
};

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl srad_Init_4F9BB0(struct lec_share *share, void *config)
{
    srad_Share_66C6B8 = share;
    srad_Config_66EDD0 = config;
    share->RegisterService_50BB16(LECMODULE_SWE_RADIO_614284, &srad_ModuleVtable_6141F0);
    srad_Share_66C6B8->RegisterService_50BB16(SCROBJECT_RADIO_614298, &srad_ObjectVtable_614200);
    return 0;
}

int __cdecl srad_Shutdown_4F9BF1(void)
{
    srad_Share_66C6B8->UnregisterService_50BBDE(SCROBJECT_RADIO_6142A8);
    return srad_Share_66C6B8->UnregisterService_50BBDE(LECMODULE_SWE_RADIO_6142B8);
}

int __cdecl srad_Startup_4F9C17(void)
{
    return 0;
}

void __cdecl srad_Cleanup_4F9C1E(void)
{
}

/* ------------------------------------------------------------------ */
/*  Metadata + instance lifecycle.                                     */
/* ------------------------------------------------------------------ */

char *__cdecl srad_Query_4F9C23(int cmd)
{
    char *result;

    switch ( cmd )
    {
        case 0:  result = RADIO_6142D0; break;
        case 1:  result = RADIO_SCREEN_OBJECT_SHORT_DESCRIPTION_6142D8; break;
        case 2:  result = RADIO_SCREEN_OBJECT_LONG_DESCRIPTION_614300; break;
        case 3:  result = RADO_614328; break;
        case 4:  result = RADIO_614330; break;
        case 5:  result = aR; break;
        default: result = srad_str_Empty_66EDE8; break;
    }
    return result;
}

int __cdecl srad_Create_4F9C88(struct srad_instance **outInstance)
{
    struct srad_instance *radio;

    *outInstance = insane_Memory_708658->Alloc_55032D(736, O_RADIO_C_614338, 180);
    if ( *outInstance == 0 )
        return (*outInstance != 0) - 1;
    radio = *outInstance;
    memset(*outInstance, 0, 736);
    radio->textColor = srad_DefaultTextColor_61424C;
    radio->textBackColor = srad_DefaultTextBackColor_614250;
    radio->borderColorCell = 0xFFFFFFFFu;
    radio->spacingCell = 1;
    strcpy(radio->onLabel, ON_614258);
    strcpy(radio->offLabel, OFF_614270);
    return 0;
}

int __cdecl srad_Destroy_4F9D51(struct srad_instance **instance)
{
    int result;
    struct srad_instance *radio;

    radio = *instance;
    if ( !instance )
        return lec_LogMessage_550950("%s line %d: Free Null handle.", O_RADIO_C_614360, 210);
    if ( !radio )
        return lec_LogMessage_550950("%s line %d: Free Null object.", O_RADIO_C_6143A8, 211);
    if ( radio->scriptText )
    {
        insane_Memory_708658->Free_550477(radio->scriptText, O_RADIO_C_6143F0, 213);
        radio->scriptText = 0;
    }
    if ( *instance )
        insane_Memory_708658->Free_550477(*instance, O_RADIO_C_614418, 215);
    result = (int)(intptr_t)instance;
    *instance = 0;
    return result;
}

int __cdecl srad_Load_4F9E13(void *fileHandle, struct srad_instance *instance)
{
    char *onText;
    char *offText;
    int textStart;
    int textSize;

    if ( instance->scriptText )
    {
        insane_Memory_708658->Free_550477(instance->scriptText, O_RADIO_C_614440, 237);
        instance->scriptText = 0;
    }
    insane_File_708644->ReadLine_51D467(fileHandle, srad_LineBuffer_66DA48, 199);
    sscanf(srad_LineBuffer_66DA48, "%ld %lx", (long *)&instance->field_210, (unsigned long *)&instance->textColor);
    insane_File_708644->ReadLine_51D467(fileHandle, srad_LineBuffer_66DA48, 79);
    onText = str_SkipTokens_505307(srad_LineBuffer_66DA48, 0);
    str_TrimString_505220(instance->onLabel, onText);
    insane_File_708644->ReadLine_51D467(fileHandle, srad_LineBuffer_66DA48, 79);
    offText = str_SkipTokens_505307(srad_LineBuffer_66DA48, 0);
    str_TrimString_505220(instance->offLabel, offText);
    insane_File_708644->ReadLine_51D467(fileHandle, srad_LineBuffer_66DA48, 79);
    insane_File_708644->ReadLine_51D467(fileHandle, srad_LineBuffer_66DA48, 79);
    insane_File_708644->ReadLine_51D467(fileHandle, srad_LineBuffer_66DA48, 199);
    textSize = 0;
    textStart = insane_File_708644->Tell_51D3C5(fileHandle);
    while ( insane_File_708644->ReadLine_51D467(fileHandle, srad_LineBuffer_66DA48, 4999) )
    {
        srad_TempToken_66C6C0[0] = 0;
        sscanf(srad_LineBuffer_66DA48, S_614470, srad_TempToken_66C6C0);
        if ( !strcmp(TEND_614474, srad_TempToken_66C6C0) )
            break;
        textSize += (int)strlen(srad_LineBuffer_66DA48);
    }
    instance->scriptText = insane_Memory_708658->Alloc_55032D(textSize + 1, O_RADIO_C_61447C, 277);
    if ( instance->scriptText != 0 )
    {
        insane_File_708644->Seek_51D3DA(fileHandle, textStart, 0);
        *instance->scriptText = 0;
        while ( insane_File_708644->ReadLine_51D467(fileHandle, srad_LineBuffer_66DA48, 4999) )
        {
            srad_TempToken_66C6C0[0] = 0;
            sscanf(srad_LineBuffer_66DA48, S_6144A4, srad_TempToken_66C6C0);
            if ( !strcmp(TEND_6144A8, srad_TempToken_66C6C0) )
                break;
            strcat(instance->scriptText, srad_LineBuffer_66DA48);
        }
        return 0;
    }
    else
    {
        insane_File_708644->ReadLine_51D467(fileHandle, srad_LineBuffer_66DA48, 79);
        lec_LogMessage_550950(CAN_T_ALLOCATE_MEMORY_FOR_RADIO_TEXT_BUFFER_6144B0);
        return -1;
    }
}

int __cdecl srad_Save_4FA0DD(void *fileHandle, struct srad_instance *instance, int indentLevel)
{
    char *textEnd;
    size_t newlineLen;
    size_t textLen;
    int i;
    char indent[80];
    struct srad_instance *radio;

    radio = instance;
    indent[0] = 0;
    for ( i = 0; i < indentLevel; ++i )
        strcat(indent, BLANK_6144DC);
    insane_File_708644->Printf_51D50C(fileHandle, S_LD_LX_6144E0, indent, radio->field_210, radio->textColor);
    insane_File_708644->Printf_51D50C(fileHandle, S_S_6144F0, indent, radio->onLabel);
    insane_File_708644->Printf_51D50C(fileHandle, S_S_6144FC, indent, radio->offLabel);
    insane_File_708644->Printf_51D50C(fileHandle, S_614508, indent);
    insane_File_708644->Printf_51D50C(fileHandle, S_614510, indent);
    insane_File_708644->Printf_51D50C(fileHandle, S_TSTART_614518, indent);
    if ( radio->scriptText )
    {
        textLen = strlen(radio->scriptText);
        if ( textLen )
        {
            insane_File_708644->Write_51D3A9(fileHandle, radio->scriptText, (unsigned int)textLen);
            textEnd = &radio->scriptText[textLen];
            newlineLen = strlen(BLANK_61452C);
            if ( strcmp(&textEnd[-(int)newlineLen], BLANK_614528) )
                insane_File_708644->Printf_51D50C(fileHandle, asc_614530);
        }
    }
    insane_File_708644->Printf_51D50C(fileHandle, S_TEND_614534, indent);
    return 0;
}

void __cdecl srad_ObjCleanup_4FA27B(void)
{
}

void __cdecl srad_Finalize_4FA280(void)
{
}

void __cdecl srad_PostLoad_4FA285(void)
{
}

void __cdecl srad_ImportFile_4FAD1D(void)
{
}

void __cdecl srad_Export_4FAD22(void)
{
}

int __cdecl srad_DragOverride_4FAD27(void)
{
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Content path.                                                      */
/* ------------------------------------------------------------------ */

int __cdecl srad_Refresh_4FA28A(struct srad_instance *radio, int force)
{
    int onHeight;
    int onWidth;
    int result;
    int maxWidth;
    int maxHeight;
    int lineH;
    signed int textLen;
    signed int i;
    int lineStart;

    (void)force;
    radio->base.stateFlags &= ~SOBJ_STATE_LINK;
    radio->base.stateFlags |= SOBJ_STATE_CODE;
    radio->base.stateFlags |= SOBJ_STATE_HITPOLY;
    radio->scriptLineCount = 0;
    onHeight = insane_Text_70862C->MeasureHeightFull_553EEA((struct text_font *)-1, (unsigned char *)radio->onLabel);
    if ( onHeight <= insane_Text_70862C->MeasureHeightFull_553EEA((struct text_font *)-1, (unsigned char *)radio->offLabel) )
        maxHeight = insane_Text_70862C->MeasureHeightFull_553EEA((struct text_font *)-1, (unsigned char *)radio->offLabel);
    else
        maxHeight = insane_Text_70862C->MeasureHeightFull_553EEA((struct text_font *)-1, (unsigned char *)radio->onLabel);
    radio->lineHeight = maxHeight;
    if ( radio->scriptText && (textLen = (signed int)strlen(radio->scriptText)) != 0 )
    {
        lineStart = 0;
        for ( i = 0; i < textLen; ++i )
        {
            if ( radio->scriptText[i + 1] == '\n' || radio->scriptText[i + 1] == '\r' )
            {
                if ( radio->scriptText[i] != '\n' && radio->scriptText[i] != '\r' )
                {
                    radio->scriptLineOffsets[radio->scriptLineCount] = lineStart;
                    radio->scriptLineLengths[radio->scriptLineCount++] = i - lineStart + 1;
                    lineH = insane_Text_70862C->MeasureHeight_553F04((struct text_font *)-1,
                                                                     (unsigned char *)&radio->scriptText[lineStart],
                                                                     i - lineStart + 1);
                    if ( lineH > radio->lineHeight )
                        radio->lineHeight = lineH;
                    if ( radio->scriptLineCount >= 20 )
                        break;
                }
                lineStart = i + 2;
            }
        }
    }
    else
    {
        radio->scriptLineCount = 1;
        radio->lineHeight = 12;
    }
    onWidth = insane_Text_70862C->MeasureWidthFull_55385E((struct text_font *)-1, (unsigned char *)radio->onLabel);
    if ( onWidth <= insane_Text_70862C->MeasureWidthFull_55385E((struct text_font *)-1, (unsigned char *)radio->offLabel) )
        maxWidth = insane_Text_70862C->MeasureWidthFull_55385E((struct text_font *)-1, (unsigned char *)radio->offLabel);
    else
        maxWidth = insane_Text_70862C->MeasureWidthFull_55385E((struct text_font *)-1, (unsigned char *)radio->onLabel);
    radio->labelWidth = maxWidth;
    radio->base.quadVerts[0].x = radio->base.rect.x;
    radio->base.quadVerts[0].y = radio->base.rect.y;
    radio->base.quadVerts[1].x = radio->base.rect.x + radio->labelWidth + 14;
    radio->base.quadVerts[1].y = radio->base.rect.y;
    radio->base.quadVerts[2].x = radio->base.rect.x + radio->labelWidth + 14;
    radio->base.quadVerts[2].y = radio->base.rect.height + radio->base.rect.y;
    radio->base.quadVerts[3].x = radio->base.rect.x;
    radio->base.quadVerts[3].y = radio->base.rect.height + radio->base.rect.y;
    result = (int)(intptr_t)radio;
    radio->dirtyFlag = 0;
    return result;
}

int __cdecl srad_Interpolate_4FA5DF(struct srad_instance *radio, int progress, int forceRedraw)
{
    int result = 0;
    int state;

    (void)progress;
    state = ((radio->base.stateFlags & SOBJ_STATE_PRESSED) != 0 ? 2 : 0) | ((radio->base.stateFlags & SOBJ_STATE_SELECTED) != 0);
    if ( !radio->dirtyFlag
      || (result = ((radio->base.stateFlags & SOBJ_STATE_PRESSED) != 0 ? 2 : 0) | ((radio->base.stateFlags & SOBJ_STATE_SELECTED) != 0),
          result != (radio->cachedFlags & 3))
       && (result = (int)(intptr_t)radio, (radio->base.stateFlags & 0xE00) == 0x600)
      || forceRedraw )
    {
        dirtyrect_AddRectMerge_50309C(&radio->base.rect);
        result = (int)(intptr_t)radio;
        radio->dirtyFlag = 1;
    }
    radio->cachedFlags = state;
    return result;
}

int __cdecl srad_Render_4FA683(struct srad_instance *radio,
                               struct insane_bitmap *bitmap, struct rect_xywh *clipRect)
{
    int result = 0;
    char *label;
    char savedChar;
    int i;
    struct rect_xywh clip;
    struct srad_instance *self;

    self = radio;
    clip.x = self->base.rect.x - self->base.borderSpacing - self->base.borderThickness;
    clip.y = self->base.rect.y - self->base.borderSpacing - self->base.borderThickness;
    clip.width = self->base.rect.width + 2 * (self->base.borderThickness + self->base.borderSpacing);
    clip.height = self->base.rect.height + 2 * (self->base.borderThickness + self->base.borderSpacing);
    if ( !clipRect || (result = rect_IntersectRect_5507E3(&clip, &clip, clipRect)) == 0 )
    {
        sobj_DrawBackground_4F09A7(
            &self->base,
            bitmap,
            &clip,
            self->base.rect.x,
            self->base.rect.y,
            self->base.rect.width,
            self->base.rect.height,
            (int)((self->base.backColor >> 24) & 0xFF));
        sobj_DrawFrame_4F0C44(
            &self->base,
            bitmap,
            &clip,
            self->base.rect.x,
            self->base.rect.y,
            self->base.rect.width,
            self->base.rect.height,
            (int)((self->base.borderColor >> 24) & 0xFF));
        for ( i = 0; ; ++i )
        {
            result = (int)(intptr_t)self;
            if ( i >= self->scriptLineCount )
                break;
            if ( i == self->currentLine )
                label = self->onLabel;
            else
                label = self->offLabel;
            insane_Text_70862C->DrawText_554350(
                (struct text_font *)-1,
                bitmap,
                &clip,
                self->base.rect.x + 7,
                self->lineHeight / 2 + self->base.rect.y + self->lineHeight * i + 7,
                (int)self->textColor,
                (int)self->textBackColor,
                64,
                0,
                label);
            savedChar = self->scriptText[self->scriptLineLengths[i] + self->scriptLineOffsets[i]];
            self->scriptText[self->scriptLineLengths[i] + self->scriptLineOffsets[i]] = 0;
            insane_Text_70862C->DrawText_554350(
                (struct text_font *)-1,
                bitmap,
                &clip,
                self->base.rect.x + self->labelWidth + 14,
                self->lineHeight / 2 + self->base.rect.y + self->lineHeight * i + 7,
                (int)self->textColor,
                (int)self->textBackColor,
                64,
                0,
                &self->scriptText[self->scriptLineOffsets[i]]);
            self->scriptText[self->scriptLineLengths[i] + self->scriptLineOffsets[i]] = savedChar;
        }
    }
    return result;
}

#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl srad_Modify_4FA944(struct srad_instance *radio)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

/* ------------------------------------------------------------------ */
/*  Editor properties form (stub) + property slots.                    */
/* ------------------------------------------------------------------ */

#pragma warning(push)
#pragma warning(disable : 4100)
int __cdecl srad_EditProperties_4FA9A8(struct srad_instance *radio)
{
    /* STUB */
    return 0;
}
#pragma warning(pop)

int __cdecl srad_OnClick_4FAD2E(struct srad_instance *radio, int x, int y, int buttons)
{
    int clampTmp;
    int clampedY;
    int line;

    (void)x;
    if ( buttons )
    {
        if ( y <= radio->base.rect.y + radio->base.rect.height - 1 )
        {
            if ( y >= radio->base.rect.y )
                clampTmp = y;
            else
                clampTmp = radio->base.rect.y;
            clampedY = clampTmp;
        }
        else
        {
            clampedY = radio->base.rect.y + radio->base.rect.height - 1;
        }
        line = radio->scriptLineCount * (clampedY - radio->base.rect.y) / radio->base.rect.height;
        if ( line != radio->currentLine )
        {
            radio->currentLine = line;
            radio->dirtyFlag = 0;
        }
    }
    return 0;
}

int __cdecl srad_SetProperty_4FADE4(struct srad_instance *radio, int propId, int value)
{
    if ( propId == 256 && radio->currentLine != value )
    {
        radio->currentLine = value;
        radio->dirtyFlag = 0;
    }
    return 0;
}

int __cdecl srad_GetProperty_4FAE1B(struct srad_instance *radio, int propId, int *outValue)
{
    if ( propId == 256 && outValue )
        *outValue = radio->currentLine;
    return 0;
}
