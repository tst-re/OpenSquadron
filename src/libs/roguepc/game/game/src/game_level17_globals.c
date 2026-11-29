/**
 * @file game_level17_globals.c
 * @brief New reconstructed string constants backing the Level 17 (Death
 *        Star) mission script (game_level17.c).
 *
 * Level 17 owns no per-mission scratch state (unlike most other
 * game_LevelN_* mission scripts) -- every ported function reads/writes
 * only shared mission.lib counters/flags. This TU exists solely for the
 * two cutscene-camera / music-range string constants that are genuinely
 * absent from the rest of the reimpl tree (verified against both the
 * per-module slice and the master pseudocode export before naming).
 *
 * Original source file: the level-17 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#include "internal/game_level17_internal.h"

/* ------------------------------------------------------------------ */
/*  Reconstructed .rdata string constants (blank in the master export --
 *  content reconstructed from the byte extent between consecutive data
 *  items. Exact byte extents confirmed against the master data export:
 *    0x6098BC -> 0x6098C3 = 0x07 (7) bytes  -> "Cam_01"                (6+NUL)
 *    0x6098C4 -> 0x6098DA = 0x17 (23) bytes -> "MUSICRNG_LevelSettings" (22+NUL)
 *    Screaming case, read back from .data. Do not "correct" it.
 */
char CAM_01_6098BC[]               = "Cam_01";
char MUSICRNG_LEVELSETTINGS_6098C4[] = "MUSICRNG_LevelSettings";
