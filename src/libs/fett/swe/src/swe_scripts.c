/**
 * @file swe_scripts.c
 * @brief SWE editor script-management cluster (7 View.c leaves): view-script
 *        release/edit, the editor toolbar callback, menu-bar teardown, the
 *        CSV database field/string ListDialog render callbacks, and the
 *        "load external file into the text editor" worker.
 *
 * gui dialog-service narrowing: the EditDialog slot in @c insane/services.h
 * (via @c gui/gui.h's @c gui_dialog_vtable) is a decompiler narrowing of the
 * real 5-arg shape; dispatched through a local function-pointer cast,
 * matching the established convention (see swe_editor_dialogs.c / srad.c /
 * stxt.c). The DestroyWindow slot narrows @c int* out-window arguments to
 * @c int; each call site here casts through the real 1-arg-pointer shape,
 * matching swe_loop.c's @c swe_ToggleScriptsPanel_506940 /
 * @c swe_ScriptsPanelCallback_5069E6. Text draws through the typed
 * TEXT.DrawText_554350 slot (font first, -1 = default font list).
 *
 * @c swe_EditorToolbar_6AE734 / @c game_MenuBar_6B0624 / @c swe_RootPanel_6B0628 /
 * @c swe_EditorFont_6B062C are already-ported globals that live in game.lib
 * (attribution debt flagged by reimpl-status, not fixed here per the
 * additive-only integration boundary); declared as cross-lib externs in
 * swe_scripts_internal.h, matching the established convention already used
 * throughout swe.lib for game.lib-owned symbols (e.g. swe_editor_dialogs.c's
 * @c game_QueueFileOpen_4EBDCA extern).
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\View.c
 */

#include <stdio.h>      /* sprintf */
#include <string.h>     /* strlen */

#include "swe/swe_scripts.h"
#include "swe/view.h"            /* swe_SymTable_6AE6A4, swe_Script{Enter,Loop,Exit}_* */
#include "swe/loop.h"            /* swe_ScriptsDisabledPanel_6AE730 */
#include "swe/swe_editor.h"      /* swe_FontCount_6AE6A0 */
#include "insane/services.h"     /* insane_Gui_708640, insane_Text_70862C, insane_Memory_708658 */
#include "insane/stdfile.h"      /* insane_File_708644 */
#include "script/service.h"      /* struct insane_script_vtable */
#include "symtable/service.h"    /* struct insane_symtable_vtable */

#include "internal/swe_scripts_internal.h"

#include "lecshare/log.h"

/* ------------------------------------------------------------------ */
/*  .rdata literals (short strings render empty in the data export;    */
/*  decoded from the decompiler manifest string table -- see file header of   */
/*  swe_editor_dialogs.c for the same convention).                     */
/* ------------------------------------------------------------------ */

/* ==================================================================== */

//----- (00506146) --------------------------------------------------------
void swe_ReleaseAllScripts_506146(void)
{
    swe_UnloadCursorAnim_507136();
    swe_FontFree_507372(1);
    insane_SymTable_708630->FreeEntry_51253F(swe_SymTable_6AE6A4);
    swe_ScriptEnter_6AE6A8 = 0;
    swe_ScriptLoop_6AE6AC = 0;
    swe_ScriptExit_6AE6B0 = 0;
    if (swe_EditorToolbar_6AE734)
        insane_Gui_708640->DestroyWindow_566ABD(&swe_EditorToolbar_6AE734);
    if (swe_ScriptsDisabledPanel_6AE730)
        insane_Gui_708640->DestroyWindow_566ABD(&swe_ScriptsDisabledPanel_6AE730);
}

//----- (0050841B) --------------------------------------------------------
void swe_DestroyMenuBar_50841B(void)
{
    insane_Gui_708640->DestroyWindow_566ABD(&game_MenuBar_6B0624);
    insane_Gui_708640->DestroyWindow_566ABD(
        &swe_RootPanel_6B0628);
    insane_Gui_708640->SetFont_556BAE(0);
    insane_Text_70862C->ClearFontList_553618((struct text_font **)&swe_EditorFont_6B062C);
}

//----- (005086E5) --------------------------------------------------------
char *__cdecl swe_ReadDbString_5086E5(int offset)
{
    int i;

    database_SeekLine_504700(swe_dbHandle_6B0578, offset, 0);
    database_ReadLine_504C56(swe_dbHandle_6B0578, swe_dbStringBuffer_6B0510, 100);
    for (i = 0; i < 101; ++i) {
        if (swe_dbStringBuffer_6B0510[i] < 32) {
            swe_dbStringBuffer_6B0510[i] = 0;
            return swe_dbStringBuffer_6B0510;
        }
    }
    return swe_dbStringBuffer_6B0510;
}

//----- (00508752) --------------------------------------------------------
char *__cdecl swe_ReadDbField_508752(int fieldIndex)
{
    int i;

    database_ReadField_504D91(swe_dbHandle_6B0578, swe_dbFieldBuffer_6B0580, 100, fieldIndex);
    for (i = 0; i < 101; ++i) {
        if (swe_dbFieldBuffer_6B0580[i] < 32) {
            swe_dbFieldBuffer_6B0580[i] = 0;
            return swe_dbFieldBuffer_6B0580;
        }
    }
    return swe_dbFieldBuffer_6B0580;
}

