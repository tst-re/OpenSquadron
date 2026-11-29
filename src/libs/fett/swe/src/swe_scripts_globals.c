/**
 * @file swe_scripts_globals.c
 * @brief Storage for the View.c globals used by swe_scripts.c and game.lib: the "scripts disabled" panel,
 *        the editor toolbar rect, and the CSV database read-back state.
 *
 * The scratch buffers are write-before-read in every consumer, so they are left zero-initialized rather
 * than reproducing the 0xFF linker-padding fill the data export shows at these addresses.
 *
 * Original source file: D:\Scoundrel\Code\Fett\source\View.c
 */

#include "swe/swe_scripts.h"
#include "swe/loop.h"           /* swe_ScriptsDisabledPanel_6AE730 */

/* "Scripts disabled" panel (swe_ToggleScriptsPanel_506940); kept here, not in
 * swe_loop.c, so the script-release / database helpers do not pull the frame loop. */
struct gui_window *swe_ScriptsDisabledPanel_6AE730;

/* ------------------------------------------------------------------ */
/*  Editor toolbar saved rect (int; guessed type in the decomp).       */
/* ------------------------------------------------------------------ */

int swe_EditorToolbarX_6AE738;
int swe_EditorToolbarY_6AE73C;
int swe_EditorDefaultWidth_6AE740;
int swe_EditorDefaultHeight_6AE744;

/* ------------------------------------------------------------------ */
/*  CSV database read-back state (swe_UpdateDatabasePath's ListDialog   */
/*  session, game.lib).                                                */
/* ------------------------------------------------------------------ */

struct database_handle *swe_dbHandle_6B0578;
char swe_dbStringBuffer_6B0510[104];
char swe_dbFieldBuffer_6B0580[104];
