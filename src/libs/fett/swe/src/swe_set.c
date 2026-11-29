/**
 * @file swe_set.c
 * @brief Runtime part of the SWE settings: swe.set reader and cursor animation loader.
 *
 * Kept when the editor dialogs are replaced by stubs (swe_editor_stubs.c); the game reads swe.set at start-up.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "swe/swe_editor.h"
#include "swe/sobj.h"
#include "swe/view.h"
#include "insane/services.h"
#include "gui/gui.h"
#include "game/menu_app.h"
#include "str/str.h"
#include "insane/stdfile.h"

static char RB_61A2E4[3] = "rb";

extern int                   game_AnimResHandle_6AE694;
extern struct insane_bitmap *game_CursorBitmap_6AE690;

int __cdecl swe_LoadSweSet_506282(char *basePath, char *fileName)
{
    if (basePath && fileName)
        return swe_LoadSetFile_507A46(basePath, fileName);
    /* STUB: interactive file dialog branch */
    return -1;
}

int __cdecl swe_LoadCursorAnim_507FEF(char *basePath, char *fileName)
{
    int  openResult;
    char fullPath[268];

    swe_UnloadCursorAnim_507136();
    sprintf(fullPath, "%s%s", basePath, fileName);
    strcpy(game_CursorAnimBasePath_6AEE48, basePath);
    strcpy(game_CursorAnimFileName_6AEF10, fileName);
    if (game_AnimResHandle_6AE694)
        insane_AnimRes_708664->Close((void **)&game_AnimResHandle_6AE694);
    openResult = insane_AnimRes_708664->Open((void **)&game_AnimResHandle_6AE694, fullPath);
    insane_Bitmap_70860C->Create_50D2C7(&game_CursorBitmap_6AE690, 100, 130, 12);
    swe_SetCursorFrame_507178(-1);
    game_AnimOption_6AE69C = insane_AnimRes_708664->GetTotalFrames(
                                 (void *)(intptr_t)game_AnimResHandle_6AE694);
    return openResult;
}

//----- (00507A46) --------------------------------------------------------
/* Quirk: the font count read from the FONT line is not bounded (more than 10
 * fonts overrun the font slot arrays). Quirk: the original leaves the count
 * uninitialised when sscanf finds no number; the port starts it at 0. */
int __cdecl swe_LoadSetFile_507A46(const char *path, const char *fileName)
{
    char *v4;
    char str[200];
    int  i;
    void *v7;
    int  v8 = 0;
    char Buffer[268];

    sprintf(Buffer, "%s%s", path, fileName);
    v7 = insane_File_708644->Open_51D360(Buffer, RB_61A2E4);
    if (!v7)
        return -103;

    insane_File_708644->ReadLine_51D467(v7, str, 199);      /* header */
    game_CursorAnimBasePath_6AEE48[0] = 0;
    insane_File_708644->ReadLine_51D467(v7, str, 199);      /* CURSOR <dir> <name> */
    sscanf(str, "%s %s", game_CursorAnimBasePath_6AEE48, game_CursorAnimFileName_6AEF10);
    if (game_CursorAnimBasePath_6AEE48[0])
        swe_LoadCursorAnim_507FEF(game_CursorAnimBasePath_6AEE48, game_CursorAnimFileName_6AEF10);

    insane_File_708644->ReadLine_51D467(v7, str, 199);      /* FONT <count> */
    v4 = str_SkipTokens_505307(str, 1);
    sscanf(v4, "%d", &v8);
    swe_FontFree_507372(1);
    for (i = 0; i < v8; ++i) {
        insane_File_708644->ReadLine_51D467(v7, str, 199);
        sscanf(str, "%s %s", swe_FontPaths_6AEF50[i], swe_FontNames_6AF720[i]);
        swe_LoadFonts_5080B6(swe_FontPaths_6AEF50[i], swe_FontNames_6AF720[i]);
    }

    insane_File_708644->ReadLine_51D467(v7, str, 199);      /* INDEX header */
    swe_LinkIndexBasePath_6B03F0[0] = 0;
    insane_File_708644->ReadLine_51D467(v7, str, 199);      /* INDEX <dir> <name> */
    sscanf(str, "%s %s", swe_LinkIndexBasePath_6B03F0, swe_LinkIndexFileName_6B04B8);
    if (swe_LinkIndexBasePath_6B03F0[0])
        swe_LoadLinkIndex_50818E(swe_LinkIndexBasePath_6B03F0, swe_LinkIndexFileName_6B04B8);

    insane_File_708644->Close_51D378(v7);
    return 0;
}

