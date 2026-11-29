/**
 * @file game_m12_5c_state.c
 * @brief BSS + .data definitions for the cross-namespace globals
 *        consumed by the M12.5c builtin wrappers (swe / sobj /
 *        database / app / input).
 *
 * Until the owning sub-libs (swe.lib / sobj.lib / database.lib /
 * app.lib) come up these globals park here. Each global keeps its
 * binary address suffix in the symbol name; the linker picks the
 * physical placement.
 *
 * Initialisers preserved verbatim from the binary's @c .data:
 *   - @c game_AnimResHandle_6AE694 starts 0 (.bss)
 *   - @c game_CursorBitmap_6AE690  starts NULL (.bss)
 *   - @c sobj_VerboseLogging_659998 starts 0 (.bss)
 *   - @c app_Instance_796620.debugWindowEnabled defaults 0 (.bss)
 *   - @c input_ScanCodeTable_609ED8 sentinel-terminated; mirror
 *     starts with a single sentinel until @c rogueKeyboard.c is ported.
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

/* GUI root panel, menu bar and editor-font list of swe_SetupDisplay_5081D0
 * (declared in game/menu_app.h). swe_EditorFont_6B062C (text_font *) lies past
 * the end of the .data raw data, so the loader zero-fills it. */
struct gui_window *swe_RootPanel_6B0628;
struct gui_window *game_MenuBar_6B0624;
int                swe_EditorFont_6B062C = 0;

/* The font slots (swe_FontPaths_6AEF50 / swe_FontNames_6AF720 /
 * swe_FontFullPaths_6AF9A0 / swe_FontCount_6AE6A0) and the file filters
 * (swe_CursorFileFilter_619ED0, swe_FontFileFilter_619F28, ...) are defined in
 * swe.lib (swe_editor_dialogs.c) and declared in swe/swe_editor.h. */

/* The database-cursor scratch buffers (Sort / Filter / IndexCreate) and the
 * CSV file filter are owned by database.c (swe.lib) as database_*_<hexaddr>. */

/* Cursor anim state. game_AnimResHandle_6AE694 / game_CursorBitmap_6AE690
 * are NOT defined by swe.lib (referenced as externs) -- game.lib keeps
 * them. game_AnimOption_6AE69C / game_CursorAnimBasePath_6AEE48 /
 * game_CursorAnimFileName_6AEF10 ARE now owned by swe.lib; their game.lib
 * duplicates were removed (Unit 4b de-stub, LNK2005). */
int                    game_AnimResHandle_6AE694;
struct insane_bitmap  *game_CursorBitmap_6AE690;
/* Slice 5b: game_CursorFrame_6AE698 (the active cursor frame index) is read
 * + written by swe_SetCursorFrame_507178 (game_menu_app.c). Owned here next
 * to the other cursor-anim globals; starts 0 (.bss). */
int                    game_CursorFrame_6AE698;

/* ------------------------------------------------------------------ */
/*  SOBJ                                                               */
/* ------------------------------------------------------------------ */

/* Unit 4b de-stub: the entire SOBJ global block (sobj_list_7085F0,
 * sobj_LastSearchName_659680, sobj_CurrentInstance_65998C,
 * sobj_HiliteInstance_659990, sobj_VerboseLogging_659998,
 * sobj_InputStateValid_65999C) is now owned by the real swe.lib
 * (sobj_globals.c). The game.lib duplicates were removed to resolve
 * LNK2005; the externs in game/m12_5c_state.h bind to swe.lib at link. */

/* DATABASE globals (database_Handles_6A6AC8 + database_FieldBuffer_6ABA08)
 * were extracted into database.lib (src/libs/database). */

/* ------------------------------------------------------------------ */
/*  APP                                                                */
/* ------------------------------------------------------------------ */

/* app_Instance_796620: storage lives in boot.lib (boot_app_state.c). A
   competing definition here gave the same global two layouts (packed 51 B
   in boot, 4-byte-aligned 52 B here). app_LogBuffer_6DF40C (char[256]) is
   private to boot.lib's app_LogPrintf_587A50 (boot_log.c). */

/* ------------------------------------------------------------------ */
/*  INPUT                                                              */
/* ------------------------------------------------------------------ */

/* Unit 4b de-stub: input_ScanCodeTable_609ED8 is now owned by the real
 * input.lib (input_keystate.c) -- its full scancode catalog supersedes
 * the M12.5c one-element sentinel. The game.lib duplicate was removed to
 * resolve LNK2005; the extern in game/m12_5c_state.h binds to input.lib. */

/* ------------------------------------------------------------------ */
/*  String-literal globals (writable; binary stores them as char[]).   */
/* ------------------------------------------------------------------ */

char F02_LOAD_CURSOR_61A24C[]      = "^f02Load Cursor...";
char F02_LOAD_FONT_61A260[]        = "^f02Load Font...";
/* Unit 4b de-stub: FOUND_OBJECT_60E800 is now owned by swe.lib
 * (sobj_globals.c); the game.lib duplicate was removed (LNK2005). */
/* The database.c-owned string constants (DATABASE_C_* / RB_* / WB_* /
 * WT_* / CSI_EXTENSION_* / LD_* / D_LD_D_D_* / PROCESSING_RECORDS_* /
 * CANCEL_* / RECORD_*) were extracted into database.lib. */
