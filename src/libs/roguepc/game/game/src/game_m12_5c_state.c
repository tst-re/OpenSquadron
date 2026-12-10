/**
 * @file game_m12_5c_state.c
 * @brief BSS + .data definitions for the cross-namespace globals
 *        consumed by the swe builtin wrappers that no other library
 *        defines: the sound-slot table, the editor toolbar handle, the
 *        GUI root panel / menu bar / font, the cursor-anim state and the
 *        load-dialog title strings.
 *
 * The sobj, database, app and input globals declared in
 * game/m12_5c_state.h are defined by their own libraries (see the
 * section notes below). Each global keeps its binary address suffix in
 * the symbol name; the linker picks the physical placement.
 *
 * Initialisers preserved verbatim from the binary's @c .data:
 *   - @c game_AnimResHandle_6AE694 starts 0 (.bss)
 *   - @c game_CursorBitmap_6AE690  starts NULL (.bss)
 *   - @c game_CursorFrame_6AE698   starts 0 (.bss)
 *
 * Original source files: swe.c (page table + paths + filters),
 *                        sobj.c (sentinel list head + globals),
 *                        database.c (LRU + scratch), app.c (instance
 *                        + log buffer), rogueKeyboard.c (scancode
 *                        catalog).
 */

#include "game/m12_5c_state.h"
#include "gui/gui.h" /* struct gui_file_filter */

/* ------------------------------------------------------------------ */
/*  SWE                                                                */
/* ------------------------------------------------------------------ */

struct swe_sound_slot swe_SoundSlots_6A62C0[256];
struct gui_window *swe_EditorToolbar_6AE734;

/* GUI root panel, menu bar and GUI font list of swe_SetupDisplay_5081D0
 * (declared in game/menu_app.h). swe_EditorFont_6B062C (text_font *) lies past
 * the end of the .data raw data, so the loader zero-fills it. */
struct gui_window *swe_RootPanel_6B0628;
struct gui_window *game_MenuBar_6B0624;
int                swe_EditorFont_6B062C = 0;

/* The font slots (swe_FontPaths_6AEF50 / swe_FontNames_6AF720 /
 * swe_FontFullPaths_6AF9A0 / swe_FontCount_6AE6A0) and the file filters
 * (swe_CursorFileFilter_619ED0, swe_FontFileFilter_619F28, ...) are defined in
 * swe.lib (swe_fonts_cursor.c) and declared in swe/swe_editor.h. */

/* The database-cursor scratch buffers (Sort / Filter / IndexCreate) and the
 * CSV file filter are owned by database.c (swe.lib) as database_*_<hexaddr>. */

/* Cursor anim state. game_AnimResHandle_6AE694 / game_CursorBitmap_6AE690
 * are NOT defined by swe.lib (referenced as externs) -- game.lib keeps
 * them. game_AnimOption_6AE69C / game_CursorAnimBasePath_6AEE48 /
 * game_CursorAnimFileName_6AEF10 are owned by swe.lib (swe_fonts_cursor.c);
 * defining them here as well would be a duplicate symbol (LNK2005). */
int                    game_AnimResHandle_6AE694;
struct insane_bitmap  *game_CursorBitmap_6AE690;
/* game_CursorFrame_6AE698 (the active cursor frame index) is read
 * + written by swe_SetCursorFrame_507178 (game_cursor.c). Owned here next
 * to the other cursor-anim globals; starts 0 (.bss). */
int                    game_CursorFrame_6AE698;

/* ------------------------------------------------------------------ */
/*  SOBJ                                                               */
/* ------------------------------------------------------------------ */

/* The SOBJ global block (sobj_list_7085F0, sobj_LastSearchName_659680,
 * sobj_CurrentInstance_65998C, sobj_HiliteInstance_659990,
 * sobj_VerboseLogging_659998, sobj_InputStateValid_65999C) is owned by
 * swe.lib (sobj_globals.c); the externs in game/m12_5c_state.h bind to it
 * at link time. Do not redefine them here (LNK2005). */

/* DATABASE globals (database_Handles_6A6AC8 + database_FieldBuffer_6ABA08)
 * live in database.lib (src/libs/fett/database). */

/* ------------------------------------------------------------------ */
/*  APP                                                                */
/* ------------------------------------------------------------------ */

/* app_Instance_796620: storage lives in boot.lib (boot_app_state.c), packed
   51 B. Do not add a second definition: an unpacked mirror would give the
   same global two layouts. app_LogBuffer_6DF40C (char[256]) is private to
   boot.lib's app_LogPrintf_587A50 (boot_log.c). */

/* ------------------------------------------------------------------ */
/*  INPUT                                                              */
/* ------------------------------------------------------------------ */

/* input_ScanCodeTable_609ED8 (the full scancode catalog) is owned by
 * input.lib (input_keystate.c); the extern in game/m12_5c_state.h binds to
 * it at link time. */

/* ------------------------------------------------------------------ */
/*  String-literal globals (writable; binary stores them as char[]).   */
/* ------------------------------------------------------------------ */

char F02_LOAD_CURSOR_61A24C[]      = "^f02Load Cursor...";
char F02_LOAD_FONT_61A260[]        = "^f02Load Font...";
/* FOUND_OBJECT_60E800 (and OBJECT_C_60E4A0 / OBJECT_C_60E510) are owned by
 * swe.lib (sobj_globals.c). */
/* The database.c-owned string constants (DATABASE_C_* / RB_* / WB_* /
 * WT_* / CSI_EXTENSION_* / LD_* / D_LD_D_D_* / PROCESSING_RECORDS_* /
 * CANCEL_* / RECORD_*) live in database.lib. */
