/**
 * @file swe_scripts.c
 * @brief SWE script-management leaves from View.c: view-script release,
 *        menu-bar teardown and the CSV database field/string ListDialog
 *        render callbacks. The editor script functions (script edit dialog,
 *        toolbar callback, external-file loader) are not part of the playable
 *        build.
 *
 * @c swe_EditorToolbar_6AE734 / @c game_MenuBar_6B0624 / @c swe_RootPanel_6B0628 /
 * @c swe_EditorFont_6B062C live in game.lib; swe_scripts_internal.h includes
 * their owner headers.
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

/* ==================================================================== */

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

void swe_DestroyMenuBar_50841B(void)
{
    insane_Gui_708640->DestroyWindow_566ABD(&game_MenuBar_6B0624);
    insane_Gui_708640->DestroyWindow_566ABD(
        &swe_RootPanel_6B0628);
    insane_Gui_708640->SetFont_556BAE(0);
    insane_Text_70862C->ClearFontList_553618((struct text_font **)&swe_EditorFont_6B062C);
}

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

