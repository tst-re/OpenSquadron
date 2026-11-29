/**
 * @file swe_fonts_cursor.c
 * @brief The wor_CursorLoad / wor_FontLoad builtins (Gui.c) with the font-slot
 *        and cursor-animation path globals and their two file-dialog filters.
 *
 * Kept apart from swe_editor_dialogs.c so that a consumer of the live builtins
 * does not link the editor dialogs (view save, background index, settings).
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\Gui.c
 */

#include "swe/swe_editor.h"
#include "insane/services.h"    /* insane_Gui_708640 */
#include "gui/gui.h"            /* struct gui_file_filter */
#include "game/menu_app.h"      /* swe_LoadFonts_5080B6 */

/* FileDialog: (colors, title, outPath, outFilename, filter, initialDir, initialFilename);
 * returns 0 on confirm, non-zero on cancel. */
#define SWE_FILEDIALOG(colors, title, outPath, outFilename, filter, initialDir, initialFilename) \
    (insane_Gui_708640->FileDialog_55AF00((colors), (char *)(title), (outPath), (outFilename), \
                                          (filter), (initialDir), (initialFilename)))

static const char F02_LOAD_CURSOR_61A24C[] = "^f02Load Cursor...";
static const char F02_LOAD_FONT_61A260[]   = "^f02Load Font...";

char swe_FontPaths_6AEF50[10][200];
char swe_FontNames_6AF720[10][64];
char swe_FontFullPaths_6AF9A0[10][264];
int  swe_FontCount_6AE6A0;

char game_CursorAnimBasePath_6AEE48[200];
char game_CursorAnimFileName_6AEF10[64];
int  game_AnimOption_6AE69C;

/* Cursor {7, 1, ""} and Font {4, 1, ""} point at empty BSS strings; both are
 * rebuilt at boot by swe_InitViewSystem_505FA0 from the READANIM extensions. */
char swe_CursorFilterEmpty_6B04F8[4];
char swe_FontFilterEmpty_6B04FC[4];
struct gui_file_filter swe_CursorFileFilter_619ED0 = { 7, 1, { swe_CursorFilterEmpty_6B04F8 } };
struct gui_file_filter swe_FontFileFilter_619F28   = { 4, 1, { swe_FontFilterEmpty_6B04FC } };

//----- (005070CC) --------------------------------------------------------
int __cdecl swe_CursorLoad_5070CC(char *basePath, char *fileName)
{
    if (fileName && basePath)
        return swe_LoadCursorAnim_507FEF(basePath, fileName);
    if (SWE_FILEDIALOG(0, F02_LOAD_CURSOR_61A24C, game_CursorAnimBasePath_6AEE48, game_CursorAnimFileName_6AEF10,
                       &swe_CursorFileFilter_619ED0, game_CursorAnimBasePath_6AEE48, game_CursorAnimFileName_6AEF10))
        return -1;
    return swe_LoadCursorAnim_507FEF(game_CursorAnimBasePath_6AEE48, game_CursorAnimFileName_6AEF10);
}

//----- (005072BD) --------------------------------------------------------
int __cdecl swe_FontLoad_5072BD(const char *basePath, const char *fileName)
{
    if (fileName && basePath)
        return swe_LoadFonts_5080B6(basePath, fileName);
    if (SWE_FILEDIALOG(0, F02_LOAD_FONT_61A260,
                       swe_FontPaths_6AEF50[swe_FontCount_6AE6A0],
                       swe_FontNames_6AF720[swe_FontCount_6AE6A0],
                       &swe_FontFileFilter_619F28,
                       swe_FontPaths_6AEF50[swe_FontCount_6AE6A0],
                       swe_FontNames_6AF720[swe_FontCount_6AE6A0]))
        return -1;
    return swe_LoadFonts_5080B6(swe_FontPaths_6AEF50[swe_FontCount_6AE6A0],
                               swe_FontNames_6AF720[swe_FontCount_6AE6A0]);
}
