/**
 * @file game_level13_globals.c
 * @brief New globals + reconstructed string constants backing the
 *        Level 13 (Sullust) mission script (game_level13.c).
 *
 * Every global here is genuinely absent from the rest of the reimpl tree
 * (verified against both the per-module slice and the master pseudocode
 * export before naming). CAMERA_01_60972C is already owned by camera.lib
 * and is NOT redefined here -- see the `extern`-only declaration in
 * game_level13_internal.h.
 *
 * Original source file: the level-13 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 *
 * Anchor-name string constant. It comes out blank in the master data export
 * (a leading NUL truncates the whole array); the content is read back
 * byte-for-byte out of .data in the retail image, case included: the bytes
 * spell "MUSICRNG_LevelSettings" in screaming case,
 * unlike the mixed-case stem. Do not "correct" the casing. Extent is first
 * byte -> last byte, inclusive:
 *   0x609738 -> 0x60974E = 0x17 (23) bytes -> "MUSICRNG_LevelSettings" (22+NUL)
 * (0x60972C CAMERA_01 is camera.lib-owned and verified as "Camera_01"; not
 * redefined here.)
 */

#include "internal/game_level13_internal.h"

char MUSICRNG_LEVELSETTINGS_609738[] = "MUSICRNG_LevelSettings";

/* ------------------------------------------------------------------ */
/*  Level-13 per-mission scratch state -- reset by                      */
/*  game_Level13_Initialize_4E3DD0, latched by Tick_4E3E26 to fire the   */
/*  12-transmitter capacitor-destruction cutscene exactly once.          */
/* ------------------------------------------------------------------ */
int game_Level13_CapacitorCutsceneLatch_653B54 = 0;
