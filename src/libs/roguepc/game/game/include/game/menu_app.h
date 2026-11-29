/**
 * @file menu_app.h
 * @brief The SWE (Fett Gui.c) functions and globals compiled into game.lib:
 *        display set-up, cursor frame, startup script, fonts, link
 *        index, view save, database picker and the editor menu entries, so every game.lib / swe.lib translation unit sees the
 *        real prototypes.
 */
#pragma once

#include "insane/bitmap.h"

#ifdef __cplusplus
extern "C" {
#endif

struct gui_window;

/* ------------------------------------------------------------------ */
/*  Display + cursor (game_menu_app.c, game_cursor.c).                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Set the mouse cursor to ANIMRES frame @p frameIndex.
 * @param frameIndex Frame to show; a negative value re-renders the current frame.
 * @return The previous frame index, or 0 when no cursor animation / bitmap is loaded.
 * @details Clears the cursor bitmap, renders the frame into it at (0, 0) and hands it to the mouse
 *          service with the frame size (clamped to the bitmap) as the cursor rect and its centre as the
 *          hot spot.
 *
 * Quirk: the clear colour is computed as `((colorModel ? 0xFFFFFFFF : 0) with only the low byte masked
 *        to 1) + 0xFF` (`neg; sbb; and cl,1; add ecx,0FFh`): 0xFF for an indexed bitmap and 0xFFFFFF01
 *        + 0xFF = 0 (32-bit wrap) for a true-colour one.
 * Original: Gui.c
 */
int swe_SetCursorFrame_507178(int frameIndex);

/* swe_LoadCursorAnim_507FEF (Gui.c) is in the swe lib (swe/swe_editor.h);
 * game_MainWndProc_4EB2D4 is in game_roguepc.c (game/roguepc.h). */

/**
 * @brief Create the GUI root panel backed by @p bitmap (= screenBitmap), the menu bar and, in editor
 *        mode, the editor menus.
 * @param bitmap The display-format composite target (game_State.screenBitmap).
 * @param editorMode Non-zero: create the editor close button and menus.
 * @return The last CreatePanel result (0 on success).
 *
 * Quirk: the final InvalidateRect(0, 0, 0) + RepaintRect(0, 0, 0) run on every path, also after a
 *        failed CreatePanel.
 */
int __cdecl swe_SetupDisplay_5081D0(struct insane_bitmap *bitmap, int editorMode);

/* ------------------------------------------------------------------ */
/*  Gui.c bodies compiled into game.lib (game_swe.c,                   */
/*  game_swe_editor_init.c, game_swe_files.c, game_swe_database.c,     */
/*  game_swe_editor_menu.c).                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief @c ctl_KeyboardRead() builtin -- last key code captured by the input loop
 *        (game_State_658DF0.keyCode).
 * @return game_State_658DF0.keyCode (-1 on idle frames).
 */
int __cdecl swe_KeyboardRead_4EC10E(void);

/**
 * @brief @c wor_CursorFree() builtin -- release the active cursor animation + bitmap if either is
 *        loaded.
 * @return 0.
 *
 * Original: Gui.c
 */
int swe_UnloadCursorAnim_507136(void);

/**
 * @brief @c wor_FontFree(clearAll) builtin -- drops the last loaded font (or all of them when @p
 *        clearAll != 0), then reloads the rest.
 * @param clearAll Non-zero: unload every font.
 * @return -1 when no font is loaded, 0 when none remain, else the LoadFontList result.
 *
 * Quirk: LoadFontList receives 9 path pointers (swe_FontFullPaths_6AF9A0[0..8]) for up to 10 fonts.
 * Original: Gui.c
 */
int __cdecl swe_FontFree_507372(int clearAll);

/**
 * @brief Appends a font (basePath + fileName) to the font slots and reloads the whole font list.
 * @param basePath Font directory.
 * @param fileName Font file name.
 * @return -1 when all 10 slots are used, else the LoadFontList result.
 * @details Frees the current font list, then reloads all fonts via insane_Text_70862C->LoadFontList,
 *          populating text_DefaultFontList so the menu's ^fNN glyph runs resolve.
 */
int __cdecl swe_LoadFonts_5080B6(const char *basePath, const char *fileName);

/**
 * @brief Builds the editor image open/save file filters and resets the swe editor state.
 * @return Always 0.
 * @details Queries @c insane_ReadAnim_708624->GetInfo(100 + i) for i = 0..18 and stops at the first
 *          NULL or empty answer. Extension e becomes the pattern "*e" in row i of @ref
 *          game_ExtensionStrings_6AE500, and @c filters[i] of both @c swe_FontFileFilter_619F28 and @c
 *          swe_CursorFileFilter_619ED0 points at that row. The next row receives "*.*" and is the
 *          default entry: filterCount = extensions + 1, defaultIndex = extensions. With 19 extensions
 *          the "*.*" entry is row / slot 19, the last of 20.
 */
int __cdecl swe_InitViewSystem_505FA0(void);

/**
 * @brief Loads path + fileName through RESOURCE, compiles it as "Global Init Script", executes and
 *        ticks it once, then frees it.
 * @param path Directory (with trailing separator).
 * @param fileName Script file name.
 * @return 0.
 * @details Used at boot for startup.s (game_InitFettModules_4EA9F0), which installs the mouse cursor,
 *          the menu font list and the menu sound bank. The tick context is all zeros.
 */
int __cdecl swe_RunStartupScript_5061BD(const char *path, const char *fileName);

/** Image filter patterns built by swe_InitViewSystem_505FA0 (0x6AE500). */
extern char game_ExtensionStrings_6AE500[20][20];

/**
 * @brief Store the link-index path and load the index with the LINK module.
 * @param path Directory.
 * @param fileName Index file name.
 * @return The slnk_LoadIndexFile_4F1564 result.
 * @details Copies @p path / @p fileName into swe_LinkIndexBasePath_6B03F0 /
 *          swe_LinkIndexFileName_6B04B8, then calls slnk_LoadIndexFile_4F1564.
 */
int __cdecl swe_LoadLinkIndex_50818E(char *path, char *fileName);

/**
 * @brief Ask for a database file ("Use Database", *.csv), then optionally a record and a field in list
 *        dialogs.
 * @param basePath In/out directory.
 * @param fileName In/out file name.
 * @param recordIndex In/out record, or NULL.
 * @param fieldIndex In/out field, or NULL.
 * @return 0 (also when the file cannot be opened or a list is cancelled), or -1 when the file dialog is
 *         cancelled.
 *
 * Quirk: swe_dbHandle_6B0578 keeps the closed handle. Quirk: a record dialog that is skipped because @p
 *        recordIndex is NULL still seeks record 0 for the field list.
 * Original: Gui.c
 */
int __cdecl swe_UpdateDatabasePath_5085A3(char *basePath, char *fileName, int *recordIndex, int *fieldIndex);

/* ------------------------------------------------------------------ */
/*  GUI root-panel globals (game_menu_app.c).                          */
/* ------------------------------------------------------------------ */

extern struct gui_window *swe_RootPanel_6B0628;
extern struct gui_window *game_MenuBar_6B0624;
extern int                swe_EditorFont_6B062C;         /**< editor font list (text_font *) */
extern char               swe_RootPanelTitle_6B064C[4];  /**< empty root-panel title */
extern char               swe_MenuBarTitle_6B0650[4];    /**< empty menu-bar title */

/* The four built-in editor-font PRes atlases (game_fontpres_data.c). */
extern unsigned char game_FontPres0_61A648[18435];
extern unsigned char game_FontPres1_61EE50[21067];
extern unsigned char game_FontPres2_6240A0[23227];
extern unsigned char game_FontPres3_629B60[12044];

#ifdef __cplusplus
}
#endif
