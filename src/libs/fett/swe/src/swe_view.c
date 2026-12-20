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

#include <stdio.h>      /* snprintf, sscanf */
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

/* Guard: copy into a fixed buffer, cut to its size. */
static void swe_CopyPath(char *dest, size_t destSize, const char *source)
{
    snprintf(dest, destSize, "%s", source);
}

/* Guard: depth of the underlay and overlay references being read. */
static int swe_ViewNesting;

/* Parse an underlay or overlay reference one level deeper. */
static void swe_ParseNested(char *basePath, char *fileName)
{
    ++swe_ViewNesting;
    swe_ParseSLBFile_506B4F(basePath, fileName, 1, 1);
    --swe_ViewNesting;
}

int swe_ParseSLBFile_506B4F(char *basePath, char *fileName,
                            int isSubView, int isNested)
{
    void *file;
    char nameBuf[64];
    char viewName[264];
    char pathBuf[200];
    int discardEnter, discardLoop, discardExit;

    /* Guard: a view that refers to itself, directly or through others, stops
     * at SWE_MAX_VIEW_NESTING levels instead of recursing until the stack
     * overflows. */
    if (isNested && swe_ViewNesting >= SWE_MAX_VIEW_NESTING)
    {
        lec_LogMessage_550950("Views nested too deep at %s%s", basePath, fileName);
        return -1;
    }
    if (!isNested)
        swe_SetCursorFrame_507178(2);
    if (!isSubView) {
        swe_CopyPath(swe_CurrentBasePath_6AEC38, sizeof(swe_CurrentBasePath_6AEC38), basePath);
        swe_CopyPath(swe_CurrentFileName_6AED00, sizeof(swe_CurrentFileName_6AED00), fileName);
    }
    snprintf(viewName, sizeof(viewName), "%s%s", basePath, fileName);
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
    pathBuf[0] = 0;
    nameBuf[0] = 0;
    /* Guard: field widths keep each token inside its buffer. */
    sscanf(swe_LineBuffer_6AE960, "%199s %63s", pathBuf, nameBuf);
    if (nameBuf[0])
    {
        swe_ParseNested(pathBuf, nameBuf);
    }
    if (!isSubView) {
        strcpy(swe_UnderlayBasePath_6AE748, pathBuf);
        strcpy(swe_UnderlayFileName_6AE810, nameBuf);
    }

    /* Object list + view-level scripts. */
    sobj_ParseObjList_4ED304(file, swe_SymTable_6AE6A4, isSubView);
    sobj_ShowAutoHideObjects_4F1214(0);
    if (isSubView) {
        if (swe_LayerCount_6AE6B4 >= 10) {
            /* Layer table full -- load + discard the three scripts. */
            discardEnter = insane_Script_70865C->LoadFromText_50E0B5(file, swe_SymTable_6AE6A4);
            if (discardEnter)
            {
                insane_Script_70865C->ReleaseString_50FE7E(discardEnter);
            }
            discardLoop = insane_Script_70865C->LoadFromText_50E0B5(file, swe_SymTable_6AE6A4);
            if (discardLoop)
            {
                insane_Script_70865C->ReleaseString_50FE7E(discardLoop);
            }
            discardExit = insane_Script_70865C->LoadFromText_50E0B5(file, swe_SymTable_6AE6A4);
            if (discardExit)
            {
                insane_Script_70865C->ReleaseString_50FE7E(discardExit);
            }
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
    pathBuf[0] = 0;
    nameBuf[0] = 0;
    /* Guard: field widths keep each token inside its buffer. */
    sscanf(swe_LineBuffer_6AE960, "%199s %63s", pathBuf, nameBuf);
    if (nameBuf[0])
    {
        swe_ParseNested(pathBuf, nameBuf);
    }
    if (!isSubView) {
        strcpy(swe_OverlayBasePath_6AE850, pathBuf);
        strcpy(swe_OverlayFileName_6AE918, nameBuf);
    }

    insane_File_708644->Close_51D378(file);
    if (!isNested) {
        sobj_FinalizeLoad_4EEC5D();
        swe_SetCursorFrame_507178(0);
    }
    return 0;
}

int swe_LoadViewOverlay_506607(char *basePath, char *fileName)
{
    return swe_ParseSLBFile_506B4F(basePath, fileName, 1, 0);
}

char *__cdecl swe_GetCurrentFileName_5081C5(void)
{
    return swe_CurrentFileName_6AED00;
}
