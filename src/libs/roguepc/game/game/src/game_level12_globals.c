/**
 * @file game_level12_globals.c
 * @brief New globals + reconstructed string constants backing the
 *        Level 12 (Chandrila) mission script (game_level12.c).
 *
 * Every global here is genuinely absent from the rest of the reimpl tree
 * (verified against both the per-module slice and the master pseudocode
 * export before naming). The AT-ST cutscene camera name
 * (CAMERA_AT_ST_6096A0) is already owned by camera.lib and is NOT
 * redefined here -- see the `extern`-only declaration in
 * game_level12_internal.h.
 *
 * Original source file: the level-12 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#include "internal/game_level12_internal.h"

/* ------------------------------------------------------------------ */
/*  Anchor-name string constants. These come out blank in the master data
 *  export (a leading NUL truncates the whole array); every literal below
 *  is read byte-for-byte out of .data in the retail image, case included
 *  ("MUSICRNG_LevelSettings" really is screaming-case, unlike the
 *  mixed-case symbol stem). Do not "correct" the
 *  casing. Extents are first byte -> last byte, inclusive:
 *    0x60967C -> 0x609687 = 0x0C (12) bytes -> "City_Cam_01"          (11+NUL)
 *    0x609688 -> 0x60969E = 0x17 (23) bytes -> "MUSICRNG_LevelSettings" (22+NUL)
 *    0x6096B0 -> 0x6096BB = 0x0C (12) bytes -> "City_Cam_02"          (11+NUL)
 *    0x6096BC -> 0x6096C8 = 0x0D (13) bytes -> "Train_Engine"         (12+NUL)
 *    0x6096CC -> 0x6096DA = 0x0F (15) bytes -> "Train_Cargo_02"       (14+NUL)
 *    0x6096DC -> 0x6096EA = 0x0F (15) bytes -> "Train_Cargo_01"       (14+NUL)
 *    0x6096EC -> 0x6096F8 = 0x0D (13) bytes -> "Train_Engine"         (12+NUL)
 *    0x6096FC -> 0x609712 = 0x17 (23) bytes -> "MUSICRNG_LevelSettings" (22+NUL)
 *    0x609714 -> 0x60972A = 0x17 (23) bytes -> "MUSICRNG_LevelSettings" (22+NUL)
 *  (0x6096A0 CAMERA_AT_ST is camera.lib-owned; not redefined here.)
 */
char CITY_CAM_01_60967C[]                  = "City_Cam_01";
char MUSICRNG_LEVELSETTINGS_609688[]       = "MUSICRNG_LevelSettings";
char CITY_CAM_02_6096B0[]                  = "City_Cam_02";
char TRAIN_ENGINE_6096BC[]                 = "Train_Engine";
char TRAIN_CARGO_02_6096CC[]               = "Train_Cargo_02";
char TRAIN_CARGO_01_6096DC[]               = "Train_Cargo_01";
char TRAIN_ENGINE_6096EC[]                 = "Train_Engine";
char MUSICRNG_LEVELSETTINGS_6096FC[]       = "MUSICRNG_LevelSettings";
char MUSICRNG_LEVELSETTINGS_609714[]       = "MUSICRNG_LevelSettings";

/* ------------------------------------------------------------------ */
/*  Level-12 per-mission scratch state -- reset by                      */
/*  game_Level12_Initialize_4E3910, read/written by Tick_4E3A2E /        */
/*  OnCitySegment_4E3B98 / UpdateTrainProximityMusic_4E3CEE.             */
/*  TrainMusicTimer is a float countdown; the other two are int flags.   */
/* ------------------------------------------------------------------ */
float game_Level12_TrainMusicTimer_653B48 = 0.0f;
int   game_Level12_CityTickEnabled_653B4C = 0;
int   game_Level12_TrainMusicLatch_653B50 = 0;
