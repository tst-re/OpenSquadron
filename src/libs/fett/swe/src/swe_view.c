/**
 * @file swe_view.c
 * @brief SWE view (SLB file) loader -- swe_ParseSLBFile + swe_ClearCurrentView.
 *
 * Faithful ports from @c View.c. @c swe_ParseSLBFile is @c __usercall in
 * the binary (render context in EBX); the context becomes the leading
 * @c ebxCtx parameter.
 *
 * The wait / idle cursor (swe_SetCursorFrame_507178, game.lib) and the
 * post-load finalize pass (sobj_FinalizeLoad_4EEC5D) run only when the parse
 * is not nested.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\View.c
 */

#include <stdint.h>     /* intptr_t */
#include <stdio.h>      /* sprintf, sscanf */
#include <string.h>     /* strcpy */

#include "swe/view.h"
#include "swe/sobj.h"
#include "insane/stdfile.h"     /* insane_File_708644 */
#include "insane/services.h"    /* insane_Script_70865C, insane_SymTable_708630 */
#include "script/service.h"     /* struct insane_script_vtable */
#include "symtable/service.h"   /* struct insane_symtable_vtable */

#include "lecshare/log.h"

/* game.lib: wait / idle cursor frame (swe_SetCursorFrame_507178). */
#include "game/menu_app.h"

/* "rb" open mode literal (RB_61A1F8 in the binary). */
static char RB_61A1F8[3] = "rb";

/* ------------------------------------------------------------------ */
/*  View-state globals                                                 */
/* ------------------------------------------------------------------ */

char swe_CurrentBasePath_6AEC38[200];
char swe_CurrentFileName_6AED00[64];
char swe_UnderlayBasePath_6AE748[200];
char swe_UnderlayFileName_6AE810[64];
char swe_OverlayBasePath_6AE850[200];
char swe_OverlayFileName_6AE918[64];
char swe_LineBuffer_6AE960[200];

int  swe_SymTable_6AE6A4;
int  swe_ScriptEnter_6AE6A8;
int  swe_ScriptLoop_6AE6AC;
int  swe_ScriptExit_6AE6B0;
int  swe_LayerCount_6AE6B4;
int  swe_LayerScriptEnter_6AE6B8[10];
int  swe_LayerScriptLoop_6AE6E0[10];
int  swe_LayerScriptExit_6AE708[10];

//----- (00506421) --------------------------------------------------------
int swe_ClearCurrentView_506421(void)
{
    int i;

    insane_Script_70865C->StopThread_510913(-1);
    if (swe_SymTable_6AE6A4)
        insane_SymTable_708630->FreeEntry_51253F(swe_SymTable_6AE6A4);
    swe_SymTable_6AE6A4 = insane_SymTable_708630->AllocEntry_512494(0);
    swe_UnderlayBasePath_6AE748[0] = 0;
    swe_UnderlayFileName_6AE810[0] = 0;
    swe_OverlayBasePath_6AE850[0] = 0;
    swe_OverlayFileName_6AE918[0] = 0;
    sobj_DestroyAllInstances_4EC9B8();
    if (swe_ScriptEnter_6AE6A8)
        insane_Script_70865C->ReleaseString_50FE7E(swe_ScriptEnter_6AE6A8);
    if (swe_ScriptLoop_6AE6AC)
        insane_Script_70865C->ReleaseString_50FE7E(swe_ScriptLoop_6AE6AC);
    if (swe_ScriptExit_6AE6B0)
        insane_Script_70865C->ReleaseString_50FE7E(swe_ScriptExit_6AE6B0);
    swe_ScriptEnter_6AE6A8 = 0;
    swe_ScriptLoop_6AE6AC = 0;
    swe_ScriptExit_6AE6B0 = 0;
    for (i = 0; i < swe_LayerCount_6AE6B4; ++i) {
        if (swe_LayerScriptEnter_6AE6B8[i])
            insane_Script_70865C->ReleaseString_50FE7E(swe_LayerScriptEnter_6AE6B8[i]);
        if (swe_LayerScriptLoop_6AE6E0[i])
            insane_Script_70865C->ReleaseString_50FE7E(swe_LayerScriptLoop_6AE6E0[i]);
        if (swe_LayerScriptExit_6AE708[i])
            insane_Script_70865C->ReleaseString_50FE7E(swe_LayerScriptExit_6AE708[i]);
        swe_LayerScriptEnter_6AE6B8[i] = 0;
        swe_LayerScriptLoop_6AE6E0[i] = 0;
        swe_LayerScriptExit_6AE708[i] = 0;
    }
    swe_LayerCount_6AE6B4 = 0;
    return 0;
}

//----- (00506B4F) --------------------------------------------------------
int swe_ParseSLBFile_506B4F(char *basePath, char *fileName,
                            int isSubView, int isNested)
{
    void *file;
    char v10[64];
    char viewName[264];
    char basePatha[200];
    int v6, v7, v8;

    if (!isNested)
        swe_SetCursorFrame_507178(2);
    if (!isSubView) {
        strcpy(swe_CurrentBasePath_6AEC38, basePath);
        strcpy(swe_CurrentFileName_6AED00, fileName);
    }
    sprintf(viewName, "%s%s", basePath, fileName);
    file = insane_File_708644->Open_51D360(viewName, RB_61A1F8);
    if (!file) {
        lec_LogMessage_550950("Can't load view %s", viewName);
        if (!isNested)
            swe_SetCursorFrame_507178(0);
        return -1;
    }

    if (!isSubView)
        swe_ClearCurrentView_506421();

    /* Header line + underlay reference. */
    insane_File_708644->ReadLine_51D467(file, swe_LineBuffer_6AE960, 199);
    insane_File_708644->ReadLine_51D467(file, swe_LineBuffer_6AE960, 199);
    basePatha[0] = 0;
    v10[0] = 0;
    sscanf(swe_LineBuffer_6AE960, "%s %s", basePatha, v10);
    if (v10[0])
        swe_ParseSLBFile_506B4F(basePatha, v10, 1, 1);
    if (!isSubView) {
        strcpy(swe_UnderlayBasePath_6AE748, basePatha);
        strcpy(swe_UnderlayFileName_6AE810, v10);
    }

    /* Object list + view-level scripts. */
    sobj_ParseObjList_4ED304(file, (const char *)(intptr_t)swe_SymTable_6AE6A4, isSubView);
    sobj_ShowAutoHideObjects_4F1214(0);
    if (isSubView) {
        if (swe_LayerCount_6AE6B4 >= 10) {
            /* Layer table full -- load + discard the three scripts. */
            v6 = insane_Script_70865C->LoadFromText_50E0B5(file, swe_SymTable_6AE6A4);
            if (v6) insane_Script_70865C->ReleaseString_50FE7E(v6);
            v7 = insane_Script_70865C->LoadFromText_50E0B5(file, swe_SymTable_6AE6A4);
            if (v7) insane_Script_70865C->ReleaseString_50FE7E(v7);
            v8 = insane_Script_70865C->LoadFromText_50E0B5(file, swe_SymTable_6AE6A4);
            if (v8) insane_Script_70865C->ReleaseString_50FE7E(v8);
        } else {
            swe_LayerScriptEnter_6AE6B8[swe_LayerCount_6AE6B4] =
                insane_Script_70865C->LoadFromText_50E0B5(file, swe_SymTable_6AE6A4);
            swe_LayerScriptLoop_6AE6E0[swe_LayerCount_6AE6B4] =
                insane_Script_70865C->LoadFromText_50E0B5(file, swe_SymTable_6AE6A4);
            swe_LayerScriptExit_6AE708[swe_LayerCount_6AE6B4++] =
                insane_Script_70865C->LoadFromText_50E0B5(file, swe_SymTable_6AE6A4);
        }
    } else {
        swe_ScriptEnter_6AE6A8 = insane_Script_70865C->LoadFromText_50E0B5(file, swe_SymTable_6AE6A4);
        swe_ScriptLoop_6AE6AC  = insane_Script_70865C->LoadFromText_50E0B5(file, swe_SymTable_6AE6A4);
        swe_ScriptExit_6AE6B0  = insane_Script_70865C->LoadFromText_50E0B5(file, swe_SymTable_6AE6A4);
    }

    /* Overlay reference. */
    swe_LineBuffer_6AE960[0] = 0;
    insane_File_708644->ReadLine_51D467(file, swe_LineBuffer_6AE960, 199);
    basePatha[0] = 0;
    v10[0] = 0;
    sscanf(swe_LineBuffer_6AE960, "%s %s", basePatha, v10);
    if (v10[0])
        swe_ParseSLBFile_506B4F(basePatha, v10, 1, 1);
    if (!isSubView) {
        strcpy(swe_OverlayBasePath_6AE850, basePatha);
        strcpy(swe_OverlayFileName_6AE918, v10);
    }

    insane_File_708644->Close_51D378(file);
    if (!isNested) {
        sobj_FinalizeLoad_4EEC5D();
        swe_SetCursorFrame_507178(0);
    }
    return 0;
}

//----- (00506607) --------------------------------------------------------
int swe_LoadViewOverlay_506607(char *basePath, char *fileName)
{
    return swe_ParseSLBFile_506B4F(basePath, fileName, 1, 0);
}

//----- (005081C5) --------------------------------------------------------
char *__cdecl swe_GetCurrentFileName_5081C5(void)
{
    return swe_CurrentFileName_6AED00;
}
