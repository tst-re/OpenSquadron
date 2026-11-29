/**
 * @file game_level18_globals.c
 * @brief New globals + reconstructed string constants backing the
 *        Level 18 (Hoth) mission script (game_level18.c).
 *
 * Every global here is genuinely absent from the rest of the reimpl tree
 * (verified against both the per-module slice and the master pseudocode
 * export before naming). The five cutscene camera names
 * (CAMERA_FAIL_6098EC / CAMERA_FAIL_6098F8 / CAMERA_WIN_CUT_1_609904 /
 * CAMERA_ON_ATAT_609918 / CAMERA_ON_ROGUE_6099B0) are already owned by
 * camera.lib and are NOT redefined here -- see the `extern`-only
 * declarations in game_level18_internal.h.
 *
 * Original source file: the level-18 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#include "internal/game_level18_internal.h"

/* ------------------------------------------------------------------ */
/*  Anchor-name string constants. These come out blank in the master data
 *  export (a leading NUL truncates the array); all nine are read back
 *  byte-for-byte out of .data in the retail image: the bytes are
 *  lower-case reb_generator / wingman_* and screaming MUSICRNG. Extents are
 *  first byte -> last byte, inclusive:
 *    0x6098DC -> 0x6098E9 = 0x0E (14) bytes -> "reb_generator"          (13+NUL)
 *    0x609928 -> 0x60993D = 0x16 (22) bytes -> "wingman_to_big_battle"  (21+NUL)
 *    0x609940 -> 0x609950 = 0x11 (17) bytes -> "wingman_speeder1"       (16+NUL)
 *    0x609954 -> 0x609969 = 0x16 (22) bytes -> "wingman_to_big_battle"  (21+NUL)
 *    0x60996C -> 0x60997C = 0x11 (17) bytes -> "wingman_speeder2"       (16+NUL)
 *    0x609980 -> 0x609996 = 0x17 (23) bytes -> "MUSICRNG_LevelSettings" (22+NUL)
 *    0x609998 -> 0x6099AE = 0x17 (23) bytes -> "MUSICRNG_LevelSettings" (22+NUL)
 *    0x6099C0 -> 0x6099CD = 0x0E (14) bytes -> "reb_generator"          (13+NUL)
 *    0x6099D0 -> 0x6099DD = 0x0E (14) bytes -> "reb_generator"          (13+NUL)
 *  (0x6098EC/0x6098F8/0x609904/0x609918/0x6099B0 cameras are
 *  camera.lib-owned; not redefined here.)
 */
char REB_GENERATOR_6098DC[]                = "reb_generator";
char WINGMAN_TO_BIG_BATTLE_609928[]        = "wingman_to_big_battle";
char WINGMAN_SPEEDER1_609940[]             = "wingman_speeder1";
char WINGMAN_TO_BIG_BATTLE_609954[]        = "wingman_to_big_battle";
char WINGMAN_SPEEDER2_60996C[]             = "wingman_speeder2";
char MUSICRNG_LEVELSETTINGS_609980[]       = "MUSICRNG_LevelSettings";
char MUSICRNG_LEVELSETTINGS_609998[]       = "MUSICRNG_LevelSettings";
char REB_GENERATOR_6099C0[]                = "reb_generator";
char REB_GENERATOR_6099D0[]                = "reb_generator";

/* ------------------------------------------------------------------ */
/*  Level-18 per-mission scratch state -- reset by                      */
/*  game_Level18_Initialize_4E5870, read/written by Tick_4E5925 /        */
/*  OnAtatCutscene_4E5A6B / ArmRogueCutscene_4E5B1B / CueRogueTenHelp_    */
/*  4E5BF1 (see internal header for per-field notes).                    */
/* ------------------------------------------------------------------ */
int game_Level18_State0_653BC8 = 0;
int game_Level18_State1_653BCC = 0;
int game_Level18_State2_653BD0 = 0;
int game_Level18_State3_653BD4 = 0;
