#pragma once

/**
 * @file swe_scripts.h
 * @brief SWE view-script release, menu-bar teardown and the CSV database field/string readers.
 *
 *   - @ref swe_ReleaseAllScripts_506146 tears down the view scripts and panels
 *     (paired with @ref swe_ParseSLBFile_506B4F's load path).
 *   - @ref swe_DestroyMenuBar_50841B tears down the menu bar, root panel and font.
 *   - @ref swe_ReadDbString_5086E5 / @ref swe_ReadDbField_508752 are
 *     ListDialog "render(index) -> label" callbacks over the CSV database
 *     opened by @c swe_UpdateDatabasePath (game.lib).
 *
 * The editor script functions (script edit dialog, font toolbar, external script loader) are not part of
 * the playable build.
 *
 * Namespace prefix: swe_
 * Original source file: D:\Scoundrel\Code\Fett\source\View.c
 */

#include "database/database.h"  /* struct database_handle */
#include "gui/gui.h"            /* struct gui_window, struct gui_file_filter */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Editor toolbar / menu-bar state globals (defined in                */
/*  swe_scripts_globals.c)                                             */
/* ------------------------------------------------------------------ */

/** @brief Editor toolbar screen X (saved on paint, reused on next CreatePanel).
 *         Original: swe_EditorToolbarX (View.c @ 0x6AE738). */
extern int swe_EditorToolbarX_6AE738;
/** @brief Editor toolbar screen Y. Original: swe_EditorToolbarY (0x6AE73C). */
extern int swe_EditorToolbarY_6AE73C;
/** @brief Editor toolbar last width (unused by the callback; saved for parity
 *         with the X/Y/height triple). Original: swe_EditorDefaultWidth (0x6AE740). */
extern int swe_EditorDefaultWidth_6AE740;
/** @brief Editor toolbar last height. Original: swe_EditorDefaultHeight (0x6AE744). */
extern int swe_EditorDefaultHeight_6AE744;

/* ------------------------------------------------------------------ */
/*  "Edit external script file" dialog state (swe_EditViewScript's     */
/*  scriptType==3 case, game.lib -- WRONG-LIB STUB) -- defined here     */
/*  because they are otherwise MISSING everywhere.                     */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/*  CSV database read-back state (swe_UpdateDatabasePath's ListDialog   */
/*  session, game.lib -- WRONG-LIB REAL) -- defined here because they   */
/*  are otherwise MISSING everywhere.                                   */
/* ------------------------------------------------------------------ */

/** @brief Currently open database handle (opened/closed by
 *         @c swe_UpdateDatabasePath, game.lib). Original: swe_dbHandle
 *         (View.c @ 0x6B0578). */
extern struct database_handle *swe_dbHandle_6B0578;
/** @brief Scratch line buffer for @ref swe_ReadDbString_5086E5 (100 chars +
 *         null-terminate slack). Original: swe_dbStringBuffer (0x6B0510). */
extern char swe_dbStringBuffer_6B0510[104];
/** @brief Scratch field buffer for @ref swe_ReadDbField_508752 (100 chars +
 *         null-terminate slack). Original: swe_dbFieldBuffer (0x6B0580). */
extern char swe_dbFieldBuffer_6B0580[104];

/* ------------------------------------------------------------------ */
/*  Script-management API                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Release all view scripts and editor UI.
 * @details Unloads the cursor animation, clears the font pages, frees the view symbol table entry,
 *          zeroes the three view-level script handles (VIEW_ENTER/VIEW_LOOP/VIEW_EXIT), and destroys
 *          the editor toolbar + "Scripts Disabled" panel windows if either is currently shown.
 */
void swe_ReleaseAllScripts_506146(void);

/**
 * @brief Destroy the editor menu bar, root panel, and free the editor font.
 */
void swe_DestroyMenuBar_50841B(void);

/**
 * @brief ListDialog render callback: read a database string at a line offset.
 * @param offset Line offset in the currently open database (@ref swe_dbHandle_6B0578).
 * @return @ref swe_dbStringBuffer_6B0510 (static, overwritten on next call).
 * @details Seeks the current database to @p offset, reads up to 100 characters, and null-terminates the
 *          static return buffer at the first control character (byte value < 32).
 */
char *__cdecl swe_ReadDbString_5086E5(int offset);

/**
 * @brief ListDialog render callback: read a database field on the current line.
 * @param fieldIndex Field index within the current line.
 * @return @ref swe_dbFieldBuffer_6B0580 (static, overwritten on next call).
 * @details Reads field @p fieldIndex of the current database line into the static field buffer,
 *          null-terminating at the first control character.
 */
char *__cdecl swe_ReadDbField_508752(int fieldIndex);

#ifdef __cplusplus
}
#endif
