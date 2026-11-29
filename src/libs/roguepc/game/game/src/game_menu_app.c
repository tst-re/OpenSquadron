/**
 * @file game_menu_app.c
 * @brief SWE display set-up: swe_SetupDisplay_5081D0 and its menu data.
 *
 * swe_SetupDisplay_5081D0 loads the editor font, creates the GUI root panel
 * backed by @c game_State.screenBitmap and the (empty) menu bar; it ends with
 * a full invalidate + repaint. The editor menus (close button and the File /
 * Object / Tools / Config dropdowns) are not part of the playable build. The
 * window callback game_MainWndProc_4EB2D4 is in game_roguepc.c.
 *
 * The VIDEO=rogue service matches "VIDEO.app" (insane_Video), "VIDEO.display"
 * (gui) and "VIDEO.getbm" (bitmap) by prefix, so once rogueVideo's
 * Init + Startup have run (FettMain_Initialize_4DBF00 -> lec_Startup), the
 * root panel's bitmap_Create(..., -1) inherits the live display format.
 *
 * Original source file: Fett\source\Gui.c.
 */

#include <stdint.h>     /* intptr_t */
#include <windows.h>

#include "game/menu_app.h"
#include "game/roguepc.h"      /* game_MainWndProc_4EB2D4, the close-button and editor menu procs */
#include "game/state.h"
#include "insane/services.h"
#include "insane/bitmap.h"

/* ------------------------------------------------------------------ */
/*  GUI root-panel globals.                                            */
/* ------------------------------------------------------------------ */

/* swe_RootPanel_6B0628, game_MenuBar_6B0624 and swe_EditorFont_6B062C are
 * defined in game_m12_5c_state.c (swe.lib's script-release path reads them
 * without needing this display driver). */

/* Empty title strings of the root panel and the menu bar (BSS, 0x6B064C /
 * 0x6B0650): CreatePanel receives pointers to "" rather than NULL. */
char swe_RootPanelTitle_6B064C[4];
char swe_MenuBarTitle_6B0650[4];

/* ================================================================== */
/*  swe_SetupDisplay_5081D0                                             */
/* ================================================================== */

int __cdecl swe_SetupDisplay_5081D0(struct insane_bitmap *bitmap, int editorMode)
{
    int screenWidth;
    int result;
    int screenHeight;

    (void)editorMode;   /* the editor menu bar is not part of the playable build */
    result = 0;
    insane_Video_70861C->GetBounds_4E7B79(&screenWidth, &screenHeight);
    insane_Text_70862C->LoadFontList_55351D(
        (struct text_font **)&swe_EditorFont_6B062C,
        4,
        (char *)game_FontPres0_61A648,
        game_FontPres1_61EE50,
        game_FontPres2_6240A0,
        game_FontPres3_629B60);
    insane_Gui_708640->SetFont_556BAE(swe_EditorFont_6B062C);

    /* game_MainWndProc_4EB2D4 reads only the window and the message id; the
       slot type is the 8-argument gui_wndproc. */
    result = insane_Gui_708640->CreatePanel_565C70(
                 &swe_RootPanel_6B0628, 1, 0, 0, 0, screenWidth, screenHeight,
                 (gui_wndproc)&game_MainWndProc_4EB2D4, 0, 0x40021, 0, bitmap,
                 swe_RootPanelTitle_6B064C);
    if (!result) {
        result = insane_Gui_708640->CreatePanel_565C70(
                     &game_MenuBar_6B0624, 1, swe_RootPanel_6B0628, screenWidth, 0, screenWidth, 18,
                     (gui_wndproc)&game_MainWndProc_4EB2D4, 0, 0x10000, 0, 0,
                     swe_MenuBarTitle_6B0650);
    }
    insane_Gui_708640->InvalidateRect_566EE7(0, 0, 0);
    insane_Gui_708640->RepaintRect_567119(0, 0, 0);
    return result;
}
