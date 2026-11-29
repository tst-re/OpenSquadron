/**
 * @file game_level_unused_globals.c
 * @brief Globals + string constants backing the unreferenced level-script
 *        set (game_level_unused.c).
 *
 * The two music-range literals come out blank in the master data export;
 * their content was read back byte-for-byte from .data in the retail image
 * ("MUSICRNG" in screaming case). Extents are first byte -> last byte,
 * inclusive:
 *   0x6099E0 -> 0x6099F6 = 0x17 (23) bytes -> "MUSICRNG_LevelSettings" (22+NUL)
 *   0x6099F8 -> 0x609A0E = 0x17 (23) bytes -> "MUSICRNG_LevelSettings" (22+NUL)
 *
 * Original source file: an unreferenced level-script object file between
 * level 18 and level 19 (its own translation unit; the source file name is
 * not recorded in the binary).
 */

#include "internal/game_level_unused_internal.h"

char MUSICRNG_LEVELSETTINGS_6099E0[] = "MUSICRNG_LevelSettings";
char MUSICRNG_LEVELSETTINGS_6099F8[] = "MUSICRNG_LevelSettings";

/* ------------------------------------------------------------------ */
/*  Outcome latch -- cleared by game_LevelUnused_Initialize_4E5C60, set */
/*  by game_LevelUnused_Tick_4E5CC4 when either outcome branch fires.   */
/* ------------------------------------------------------------------ */
int game_LevelUnused_OutcomeLatch_653BD8 = 0;
