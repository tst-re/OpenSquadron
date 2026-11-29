#pragma once

/**
 * @file swe_editor.h
 * @brief SWE settings file and cursor/font paths shared by the runtime and the (stubbed) editor.
 *
 * The runtime part is the swe.set reader (@ref swe_LoadSetFile_507A46, called at start-up through
 * @ref swe_LoadSweSet_506282) and the cursor animation loader; both live in swe_set.c. The SWE layout
 * editor (dialogs, object import/export, SLB writer) is not part of the playable build; the entry
 * points that the runtime still references are stubs in swe_editor_stubs.c.
 *
 * Namespace prefix: swe_
 * Original source files: D:\Scoundrel\Code\Fett\source\{View,Object}.c
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  File-path / state globals                                          */
/* ------------------------------------------------------------------ */

extern char swe_LastSetPath_6AEB30[200];     /**< last .SET directory (file dialog seed) */
extern char swe_LastSetFileName_6AEBF8[64];   /**< last .SET file name */
extern char swe_LastObjPath_6AED40[200];      /**< last .SOB object directory */
extern char swe_LastObjFileName_6AEE08[64];   /**< last .SOB object file name */

extern char swe_FontPaths_6AEF50[10][200];      /**< font directories (wor_FontLoad) */
extern char swe_FontNames_6AF720[10][64];       /**< font file names */
extern char swe_FontFullPaths_6AF9A0[10][264];  /**< directory + name, handed to LoadFontList */
extern int  swe_FontCount_6AE6A0;               /**< number of loaded fonts (0..10) */

extern char swe_LinkIndexBasePath_6B03F0[200];  /**< link-index directory */
extern char swe_LinkIndexFileName_6B04B8[64];   /**< link-index file name */

extern char game_CursorAnimBasePath_6AEE48[200]; /**< cursor-anim directory */
extern char game_CursorAnimFileName_6AEF10[64];  /**< cursor-anim file name */
extern int  game_AnimOption_6AE69C;              /**< non-zero == a cursor anim is loaded */

/* File-dialog filters (struct gui_file_filter, gui/gui.h). Set / View / Sob /
 * Index are pre-initialised {0, 2, "*.<ext>", "*.*"}; Cursor {7, 1, ""} and
 * Font {4, 1, ""} are rebuilt at boot by swe_InitViewSystem_505FA0 from the
 * READANIM extensions. */
struct gui_file_filter;
extern struct gui_file_filter swe_SetFileFilter_619D70;     /**< "*.set" (Load / Save Settings) */
extern struct gui_file_filter swe_ViewFileFilter_619E20;    /**< "*.slb" (views, templates) */
extern struct gui_file_filter swe_SobFileFilter_619E78;     /**< "*.sob" (object import / export) */
extern struct gui_file_filter swe_CursorFileFilter_619ED0;  /**< Load Cursor */
extern struct gui_file_filter swe_FontFileFilter_619F28;    /**< Load Font */
extern struct gui_file_filter swe_IndexFileFilter_619F80;   /**< "*.idx" (Load Index) */
extern char swe_CursorFilterEmpty_6B04F8[4];                /**< initial Cursor filter entry "" */
extern char swe_FontFilterEmpty_6B04FC[4];                  /**< initial Font filter entry "" */

/* ------------------------------------------------------------------ */
/*  Editor file I/O (View.c)                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Parse + load a SWE .SET configuration file.
 * @param path Directory path.
 * @param fileName .SET file name.
 * @return 0 on success, -103 if the file could not be opened.
 * @details Text format (line based): a header line, then "CURSOR <dir> <name>", a "FONT <count>" line
 *          followed by <count> page "<dir> <name>" lines, an "INDEX" header line, then "INDEX <dir>
 *          <name>". Loads the cursor animation, each font page (via @ref swe_LoadFonts_5080B6), and the
 *          link index.
 */
int __cdecl swe_LoadSetFile_507A46(const char *path, const char *fileName);

/**
 * @brief Load the cursor animation basePath + fileName and create its bitmap.
 * @param basePath Directory prefix.
 * @param fileName Animation file name.
 * @return The ANIMRES Open result.
 *
 * Original: Gui.c
 */
int __cdecl swe_LoadCursorAnim_507FEF(char *basePath, char *fileName);

/* ------------------------------------------------------------------ */
/*  Gui dialog wrappers (View.c)                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Load a .SET file (swe_LoadSetFile); with a NULL path or name asks for it in a "Load Settings"
 *        dialog.
 * @details Returns -1 when the dialog is cancelled. At boot game_InitFettModules passes "swe.set",
 *          which the retail data does not ship (-103).
 */
int __cdecl swe_LoadSweSet_506282(char *basePath, char *fileName);
/**
 * @brief wor_CursorLoad builtin -> swe_LoadCursorAnim (or file dialog if no path).
 */
int __cdecl swe_CursorLoad_5070CC(char *basePath, char *fileName);
/** @brief Load-Font(page) file dialog -> swe_LoadFonts. */
int __cdecl swe_FontLoad_5072BD(const char *basePath, const char *fileName);
/** @brief Load Index file dialog -> swe_LoadLinkIndex. */

/* The per-frame object input handler is sobj_EditorInput_4EDE73 (swe/sobj.h). */

#ifdef __cplusplus
}
#endif
