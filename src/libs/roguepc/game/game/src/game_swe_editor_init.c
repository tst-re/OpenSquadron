/**
 * @file game_swe_editor_init.c
 * @brief Boot-time SWE setup: cursor / font file-dialog filters from the
 *        READANIM extensions, the reset of the swe view and script state
 *        block, and the startup-script runner.
 *
 * Original source file: Fett\source\Gui.c
 */

#include <stdio.h>      /* sprintf */
#include <string.h>     /* strcpy, memset */

#include "game/m12_5c_state.h"   /* cursor anim globals, swe_EditorToolbar */
#include "gui/gui.h"             /* struct gui_file_filter */
#include "swe/view.h"            /* swe_SymTable / view + layer script handles, underlay / overlay paths */
#include "swe/loop.h"            /* swe_ScriptsDisabledPanel_6AE730, swe_FileLoadBusy_6AE958 */
#include "swe/swe_editor.h"      /* swe_FontCount_6AE6A0, swe_Font/CursorFileFilter */
#include "swe/swe_scripts.h"     /* swe_EditorToolbarX/Y, swe_EditorDefaultWidth/Height */
#include "game/menu_app.h"       /* own prototype, game_ExtensionStrings_6AE500 */
#include "insane/services.h"     /* insane_ReadAnim_708624, insane_SymTable_708630 */
#include "symtable/service.h"    /* struct insane_symtable_vtable */
#include "script/service.h"      /* struct insane_script_vtable */
#include "swe/loop.h"            /* struct swe_tick_context */

/** @brief Pattern format for one image extension ("*" + extension). Original: S_61A018. */
static char S_61A018[4] = "*%s";
/** @brief Catch-all pattern, the last and default filter entry. Original: ANY_EXTENSION_61A01C. */
static char ANY_EXTENSION_61A01C[4] = "*.*";

/**
 * @brief Pattern strings referenced by the cursor / font file-dialog filters:
 *        one 20-byte row per filter entry.
 *
 * Original: game_ExtensionStrings (swe.c @ 0x6AE500), char[20][20].
 */
char game_ExtensionStrings_6AE500[20][20];

int __cdecl swe_InitViewSystem_505FA0(void)
{
    char *extension;
    int   i;
    int   filterCount;

    for (i = 0; i < 19; ++i) {
        extension = insane_ReadAnim_708624->GetInfo(i + 100);
        if (!extension || !*extension)
            break;
        /* No length check: an extension longer than 18 characters overruns the row. */
        sprintf(game_ExtensionStrings_6AE500[i], S_61A018, extension);
        swe_FontFileFilter_619F28.filters[i] = game_ExtensionStrings_6AE500[i];
        swe_CursorFileFilter_619ED0.filters[i] = game_ExtensionStrings_6AE500[i];
    }
    swe_CursorFileFilter_619ED0.filters[i] = game_ExtensionStrings_6AE500[i];
    swe_FontFileFilter_619F28.filters[i] = game_ExtensionStrings_6AE500[i];
    filterCount = i + 1;
    strcpy(game_ExtensionStrings_6AE500[i], ANY_EXTENSION_61A01C);
    swe_FontFileFilter_619F28.defaultIndex = filterCount - 1;
    swe_FontFileFilter_619F28.filterCount  = filterCount;
    swe_CursorFileFilter_619ED0.defaultIndex = filterCount - 1;
    swe_CursorFileFilter_619ED0.filterCount  = filterCount;

    /* The 716-byte state block, member by member in address order (the
     * globals are not contiguous here). */
    game_CursorBitmap_6AE690    = NULL;   /* 0x6AE690 */
    game_AnimResHandle_6AE694   = 0;      /* 0x6AE694 */
    game_CursorFrame_6AE698     = 0;      /* 0x6AE698 */
    game_AnimOption_6AE69C      = 0;      /* 0x6AE69C */
    swe_FontCount_6AE6A0 = 0;      /* 0x6AE6A0 */
    swe_SymTable_6AE6A4         = 0;      /* 0x6AE6A4 */
    swe_ScriptEnter_6AE6A8      = 0;      /* 0x6AE6A8 */
    swe_ScriptLoop_6AE6AC       = 0;      /* 0x6AE6AC */
    swe_ScriptExit_6AE6B0       = 0;      /* 0x6AE6B0 */
    swe_LayerCount_6AE6B4       = 0;      /* 0x6AE6B4 */
    memset(swe_LayerScriptEnter_6AE6B8, 0, sizeof(swe_LayerScriptEnter_6AE6B8));   /* 0x6AE6B8, 40 */
    memset(swe_LayerScriptLoop_6AE6E0, 0, sizeof(swe_LayerScriptLoop_6AE6E0));     /* 0x6AE6E0, 40 */
    memset(swe_LayerScriptExit_6AE708, 0, sizeof(swe_LayerScriptExit_6AE708));     /* 0x6AE708, 40 */
    swe_ScriptsDisabledPanel_6AE730        = NULL; /* 0x6AE730 */
    swe_EditorToolbar_6AE734      = NULL; /* 0x6AE734 */
    swe_EditorToolbarX_6AE738     = 0;    /* 0x6AE738 */
    swe_EditorToolbarY_6AE73C     = 0;    /* 0x6AE73C */
    swe_EditorDefaultWidth_6AE740 = 0;    /* 0x6AE740 */
    swe_EditorDefaultHeight_6AE744 = 0;   /* 0x6AE744 */
    memset(swe_UnderlayBasePath_6AE748, 0, sizeof(swe_UnderlayBasePath_6AE748));   /* 0x6AE748, 200 */
    memset(swe_UnderlayFileName_6AE810, 0, sizeof(swe_UnderlayFileName_6AE810));   /* 0x6AE810, 64 */
    memset(swe_OverlayBasePath_6AE850, 0, sizeof(swe_OverlayBasePath_6AE850));     /* 0x6AE850, 200 */
    memset(swe_OverlayFileName_6AE918, 0, sizeof(swe_OverlayFileName_6AE918));     /* 0x6AE918, 64 */
    swe_FileLoadBusy_6AE958       = 0;    /* 0x6AE958, last dword of the block */

    swe_SymTable_6AE6A4 = insane_SymTable_708630->AllocEntry_512494(0);
    swe_ScriptEnter_6AE6A8 = 0;
    swe_ScriptLoop_6AE6AC = 0;
    swe_ScriptExit_6AE6B0 = 0;
    swe_EditorToolbar_6AE734 = NULL;
    swe_ScriptsDisabledPanel_6AE730 = NULL;
    swe_EditorToolbarX_6AE738 = 0;
    swe_EditorToolbarY_6AE73C = 0;
    swe_EditorDefaultWidth_6AE740 = 100;
    swe_EditorDefaultHeight_6AE744 = 100;
    swe_LayerCount_6AE6B4 = 0;
    swe_FileLoadBusy_6AE958 = 0;
    return 0;
}

/* insane_Resource_708660 is typed void * in insane/services.h; the RESOURCE
 * service vtable's first two slots are Load / Free (resource.lib
 * insane_resource_vtable). Local view of those two slots. */
struct game_resource_vtable_view {
    int  (__cdecl *Load_5514AD)(char **outData, int *outSize, const char *path);
    int *(__cdecl *Free_551598)(char **dataPtr);
};

/** @brief Script-name label passed to LoadCode. Original: GLOBAL_INIT_SCRIPT_61A028. */
static char GLOBAL_INIT_SCRIPT_61A028[] = "Global Init Script";

int __cdecl swe_RunStartupScript_5061BD(const char *path, const char *fileName)
{
    struct swe_tick_context tickContext;
    char  fullPath[264];
    int   codeEntry;
    char *scriptText;
    int   scriptSize;
    struct game_resource_vtable_view *resource =
        (struct game_resource_vtable_view *)insane_Resource_708660;

    sprintf(fullPath, "%s%s", path, fileName);
    if (!resource->Load_5514AD(&scriptText, &scriptSize, fullPath)) {
        codeEntry = insane_Script_70865C->LoadCode_50F421(scriptText, 0, GLOBAL_INIT_SCRIPT_61A028, scriptSize, 0);
        if (codeEntry) {
            memset(&tickContext, 0, 0x1Cu);
            insane_Script_70865C->Execute_510881(codeEntry, 0);
            insane_Script_70865C->Tick_510C8E(&tickContext, 0);
            insane_Script_70865C->ReleaseString_50FE7E(codeEntry);
        }
        resource->Free_551598(&scriptText);
    }
    return 0;
}
