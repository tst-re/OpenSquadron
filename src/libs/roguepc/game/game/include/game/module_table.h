#pragma once

/**
 * @file module_table.h
 * @brief The LecShare boot tables of the application object file: the
 *        module-init table, the application interface-subscription table,
 *        the per-module device flags, and the bundle disk-swap callback.
 *
 * game_InitLecShare_4EA42C / game_InitApplication_4EA726 (game/init_app.h)
 * assemble the module-list string from game_ModuleFlags_658830, run
 * lec_Initialize_50B720 over lec_ModuleInitTable_60D450 and BatchSubscribe
 * game_LecShareInterfaces_60D320.
 *
 * Original source file: unknown (application object file, no assert string).
 */

#include "lecshare/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Per-module device flags.                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Native (rogue) vs INSANE module-variant selector flags.
 *
 * Each non-zero field selects the native @c =rogue variant of that
 * device service; zero selects @c =insane. The PC build ships every
 * field at -1 (all native), so the assembled module-list string is
 * "VIDEO=rogue MOUSE=rogue KEYBOARD=rogue JOYSTICK=rogue MEMORY=rogue".
 *
 * Original: game_module_flags (game.c local typelib).
 */
struct game_module_flags {
    int useNativeVideo;
    int useNativeMemory;
    int useNativeMouse;
    int useNativeKeyboard;
    int useNativeJoystick;
};
_Static_assert(sizeof(struct game_module_flags) == 20, "game_module_flags must be 20 bytes");

/**
 * @brief Module-variant flags. PC default = { -1, -1, -1, -1, -1 }.
 *
 * Original: game_ModuleFlags (game.c @ 0x658830).
 */
extern struct game_module_flags game_ModuleFlags_658830;

/* ------------------------------------------------------------------ */
/*  LecShare boot tables.                                              */
/* ------------------------------------------------------------------ */

/**
 * @brief 53-entry module-init table (52 registrars + NULL terminator)
 *        driving @ref lec_Initialize_50B720.
 * @details Port change: the original has 51 registrars; the layer for files of mods (modfilio) is added.
 *
 * Original: lec_ModuleInitTable (game.c @ 0x60D450).
 */
extern struct lec_module_def lec_ModuleInitTable_60D450[53];

/**
 * @brief 25-entry application interface-subscription table (24 service
 *        slots + NULL terminator) passed to @c BatchSubscribe.
 *
 * Original: game_LecShareInterfaces (game.c @ 0x60D320).
 */
extern struct lec_interface_entry game_LecShareInterfaces_60D320[25];

/* ------------------------------------------------------------------ */
/*  Disk-swap callback.                                                */
/* ------------------------------------------------------------------ */

/**
 * @brief Bundle disk-swap callback registered with @c bundle_SetConfig key 4: shows the "insert disk"
 *        splash (disk number diskIndex + 1) and waits for a key; ESC quits the program.
 * @details At most 199 characters of the text are shown.
 * @param diskIndex Bundle index of the archive that could not be opened.
 * @param attempt Retry counter from the bundle layer (not read).
 * @return 0 (retry).
 */
int __cdecl game_ShowDiskSwapPrompt_5036F0(int diskIndex, int attempt);

#ifdef __cplusplus
}
#endif
