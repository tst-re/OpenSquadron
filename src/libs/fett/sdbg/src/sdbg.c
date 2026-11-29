/**
 * @file sdbg.c
 * @brief SDBG -- the SWE DEBUG module (LECMODULE=swe_debug). The whole module:
 *        the lifecycle vtable + Init/Shutdown registration, Startup (enumerate
 *        the DEBUG sub-services), Cleanup (teardown), ToggleWindow (create or
 *        destroy the debug panel), the panel's WndProc (module-choice dialog +
 *        VirtHerc terminal render) and SetVisible.
 *
 * Original source file: Fett\source\Debug.c
 */

#include <stdint.h>          /* intptr_t */

#include "sdbg/sdbg.h"
#include "lecshare/log.h"    /* lec_LogMessage_550950 */
#include "insane/services.h" /* insane_Gui_708640, insane_Text_70862C, insane_VirtHerc_708618 */
#include "insane/bitmap.h"   /* bitmap_FillRect_530830, struct insane_bitmap */

/* ------------------------------------------------------------------ */
/*  String-literal constants (Debug.c .rdata).                         */
/* ------------------------------------------------------------------ */

static char LECMODULE_SWE_DEBUG_60EC58[20] = "LECMODULE=swe_debug";
static char LECMODULE_SWE_DEBUG_60EC6C[20] = "LECMODULE=swe_debug";
static char DEBUG_60EC80[6] = "DEBUG";
static char DEBUG_60EC88[6] = "DEBUG";
static char DEBUG_C_60EC90[38] = "D:\\Scoundrel\\Code\\Fett\\source\\Debug.c";
static char DEBUG_60ECD4[6] = "DEBUG";
static char DEBUG_C_60ECDC[38] = "D:\\Scoundrel\\Code\\Fett\\source\\Debug.c";
static char DEBUG_DATA_60ED20[11] = "Debug Data";
static char F01_SET_60ED2C[11] = "^f01Set...";
static char F02_CHOOSE_MODULE_TO_MODIFY_60ED38[28] = "^f02Choose module to modify";

/* ------------------------------------------------------------------ */
/*  Module vtable + globals (Debug.c .data / .bss).                    */
/* ------------------------------------------------------------------ */

struct lec_module_vtable sdbg_ModuleVtable_60EC48 = {
    &sdbg_Init_4F26B0,
    &sdbg_Shutdown_4F26DD,
    &sdbg_Startup_4F26F2,
    &sdbg_Cleanup_4F2872,
};

int                          sdbg_ActivePanel_669A30;
struct lec_share            *sdbg_Share_669A34;
char                        *sdbg_ServiceNames_669A38[20];
struct insane_debug_vtable  *sdbg_ServiceVtables_669A88[20];
struct gui_window           *sdbg_PanelWindow_669AD8;       /* the debug panel window */
int                          sdbg_Visible_669ADC;
void                        *sdbg_Config_669AE0;
int                          sdbg_WindowX_669AE8;
int                          sdbg_WindowY_669AEC;
int                          sdbg_WindowW_669AF0;
int                          sdbg_WindowH_669AF4;
int                          sdbg_ServiceCount_669AF8;

/* ------------------------------------------------------------------ */
/*  Module lifecycle.                                                  */
/* ------------------------------------------------------------------ */

int __cdecl sdbg_Init_4F26B0(struct lec_share *share, void *param)
{
    sdbg_Share_669A34 = share;
    sdbg_Config_669AE0 = param;
    share->RegisterService_50BB16(LECMODULE_SWE_DEBUG_60EC58, &sdbg_ModuleVtable_60EC48);
    return 0;
}

int sdbg_Shutdown_4F26DD(void)
{
    return sdbg_Share_669A34->UnregisterService_50BBDE(LECMODULE_SWE_DEBUG_60EC6C);
}

int sdbg_Startup_4F26F2(void)
{
    char *entryName;
    int i;
    int j;
    int serviceTotal;

    sdbg_Visible_669ADC = 0;
    sdbg_PanelWindow_669AD8 = 0;
    sdbg_ActivePanel_669A30 = 0;
    sdbg_WindowX_669AE8 = 380;
    sdbg_WindowY_669AEC = 20;
    sdbg_WindowW_669AF0 = 260;
    sdbg_WindowH_669AF4 = 460;
    sdbg_ServiceCount_669AF8 = 0;
    serviceTotal = sdbg_Share_669A34->GetObjectsOfTypeCount_50C1B2(DEBUG_60EC80);
    for ( i = 0; i < serviceTotal && i < 20; ++i )
    {
        entryName = sdbg_Share_669A34->FindService_50BFB8(DEBUG_60EC88, i);
        if ( !entryName )
        {
            lec_LogMessage_550950("%s line %d: GetEntry Error.", DEBUG_C_60EC90, 112);
            return -1;
        }
        sdbg_ServiceVtables_669A88[sdbg_ServiceCount_669AF8] =
            (struct insane_debug_vtable *)sdbg_Share_669A34->GetService_50BC78(DEBUG_60ECD4, entryName);
        if ( !sdbg_ServiceVtables_669A88[sdbg_ServiceCount_669AF8] )
        {
            lec_LogMessage_550950("%s line %d: GetEntry Error.", DEBUG_C_60ECDC, 120);
            return -2;
        }
        sdbg_ServiceNames_669A38[sdbg_ServiceCount_669AF8] =
            sdbg_ServiceVtables_669A88[sdbg_ServiceCount_669AF8]->GetInfo(0);
        ++sdbg_ServiceCount_669AF8;
    }
    for ( j = 0; j < sdbg_ServiceCount_669AF8; ++j )
        sdbg_ServiceVtables_669A88[j]->SetFlags(0);
    return 0;
}

void sdbg_Cleanup_4F2872(void)
{
    int i;

    if ( sdbg_PanelWindow_669AD8 )
        insane_Gui_708640->DestroyWindow_566ABD(&sdbg_PanelWindow_669AD8);
    for ( i = 0; i < sdbg_ServiceCount_669AF8; ++i )
    {
        sdbg_ServiceVtables_669A88[i]->SetFlags(0);
        if ( sdbg_ServiceCount_669AF8 < 20 )
            sdbg_Share_669A34->ReleaseService_50BDBD(sdbg_ServiceVtables_669A88[sdbg_ServiceCount_669AF8]);
        else
            sdbg_Share_669A34->ReleaseService_50BDBD(sdbg_PanelWindow_669AD8);
    }
    sdbg_ServiceCount_669AF8 = 0;
}

int sdbg_ToggleWindow_4F28E8(void)
{
    int result;
    int j;
    int i;

    result = 0;

    if ( !sdbg_Visible_669ADC || sdbg_PanelWindow_669AD8 )
    {
        if ( !sdbg_Visible_669ADC && sdbg_PanelWindow_669AD8 )
        {
            result = insane_Gui_708640->DestroyWindow_566ABD(&sdbg_PanelWindow_669AD8);
            for ( i = 0; i < sdbg_ServiceCount_669AF8; ++i )
                result = sdbg_ServiceVtables_669A88[i]->SetFlags(0);
        }
    }
    else
    {
        result = insane_Gui_708640->CreatePanel_565C70(
                     &sdbg_PanelWindow_669AD8,
                     1,
                     0,
                     sdbg_WindowX_669AE8,
                     sdbg_WindowY_669AEC,
                     sdbg_WindowW_669AF0,
                     sdbg_WindowH_669AF4,
                     (gui_wndproc)&sdbg_DebugPanelWndProc_4F2A55,
                     0,
                     720914,
                     0,
                     0,
                     DEBUG_DATA_60ED20);
        if ( sdbg_PanelWindow_669AD8 )
            result = insane_Gui_708640->CreateButton_564CA0(
                         0,
                         20,
                         sdbg_PanelWindow_669AD8,
                         -25,
                         5,
                         80,
                         18,
                         (gui_wndproc)&sdbg_DebugPanelWndProc_4F2A55,
                         0,
                         4096,
                         0,
                         F01_SET_60ED2C,
                         115);
        for ( j = 0; j < sdbg_ServiceCount_669AF8; ++j )
            result = sdbg_ServiceVtables_669A88[j]->SetFlags((sdbg_ActivePanel_669A30 != j) - 1);
    }
    if ( sdbg_PanelWindow_669AD8 )
    {
        insane_Gui_708640->InvalidateRect_566EE7(sdbg_PanelWindow_669AD8, 0, 0);
        insane_Gui_708640->RepaintRect_567119(sdbg_PanelWindow_669AD8, 0, 0);
        return 0; /* the original returns the EAX residue of RepaintRect (void) */
    }
    return result;
}

int __cdecl sdbg_DebugPanelWndProc_4F2A55(struct gui_window *window, int msg, int submsg)
{
    struct insane_bitmap *bitmap;
    int rowCount;
    int row;
    int textY;
    struct text_font *font;
    char *rowText;
    int choice;
    int i;

    if ( msg == 5 )
    {
        if ( submsg == 30 )
        {
            sdbg_Visible_669ADC = 0;
        }
        else if ( !submsg )
        {
            choice = insane_Gui_708640->ChoiceDialog_559EB0(
                      0,
                      F02_CHOOSE_MODULE_TO_MODIFY_60ED38,
                      sdbg_ServiceCount_669AF8,
                      sdbg_ServiceNames_669A38,
                      0);
            if ( choice >= 0 )
            {
                sdbg_ActivePanel_669A30 = choice;
                for ( i = 0; i < sdbg_ServiceCount_669AF8; ++i )
                    sdbg_ServiceVtables_669A88[i]->SetFlags((sdbg_ActivePanel_669A30 != i) - 1);
            }
        }
    }
    else if ( msg == 10 )
    {
        rowCount = insane_VirtHerc_708618->GetHeight_5B8C13();
        font = (struct text_font *)(intptr_t)insane_Gui_708640->GetFont_556BF7();
        bitmap = window->rootBitmap;
        bitmap_FillRect_530830(bitmap,
            &window->clientLocal,
            window->clientLocal.x,
            window->clientLocal.y,
            window->clientLocal.width,
            window->clientLocal.height,
            0);
        row = 0;
        textY = 5;
        while ( row < rowCount )
        {
            rowText = (char *)insane_VirtHerc_708618->GetRowPtr_5B8C30(row);
            insane_Text_70862C->DrawText_554350(
                font,
                bitmap,
                &window->clientLocal,
                window->clientLocal.x + 4,
                textY + window->clientLocal.y,
                6,
                0,
                0,
                &window->clientLocal,
                rowText);
            textY += insane_Text_70862C->MeasureHeightFull_553EEA(font, (unsigned char *)rowText);
            ++row;
        }
    }
    return 0;
}

