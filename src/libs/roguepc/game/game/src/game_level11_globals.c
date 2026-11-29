/**
 * @file game_level11_globals.c
 * @brief New globals + reconstructed string constants backing the
 *        Level 11 (Fest) mission script (game_level11.c).
 *
 * Every global here is genuinely absent from the rest of the reimpl tree
 * (verified against both the per-module slice and the master pseudocode
 * export before naming).
 *
 * Original source file: the level-11 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#include "internal/game_level11_internal.h"

/* ------------------------------------------------------------------ */
/*  Reconstructed .rdata string constants (blank in the master export --
 *  content reconstructed from the byte extent between consecutive data
 *  items, following the naming-stem convention already used for the
 *  Level-12 MUSICRNG_LevelSettings literals). Exact byte extents
 *  confirmed against the master data export:
 *    0x609598 -> 0x6095B1 = 0x19 (25) bytes -> "HeavyLifterShuttleCamera" (24+NUL)
 *    0x6095B4 -> 0x6095BD = 0x09 (9)  bytes -> "AT_PT_01"                 (8+NUL)
 *    0x6095C0 -> 0x6095C9 = 0x09 (9)  bytes -> "AT_PT_02"                 (8+NUL)
 *    0x6095CC -> 0x6095D5 = 0x09 (9)  bytes -> "AT_PT_03"                 (8+NUL)
 *    0x6095D8 -> 0x6095F1 = 0x19 (25) bytes -> "HeavyLifterShuttleCamera" (24+NUL)
 *    0x6095F4 -> 0x609603 = 0x0F (15) bytes -> "FacilityCamera"           (14+NUL)
 *    0x609604 -> 0x60961B = 0x17 (23) bytes -> "MUSICRNG_LevelSettings"   (22+NUL)
 *    0x60961C -> 0x609633 = 0x17 (23) bytes -> "MUSICRNG_LevelSettings"   (22+NUL)
 *    0x609634 -> 0x60964B = 0x17 (23) bytes -> "MUSICRNG_LevelSettings"   (22+NUL)
 *    0x60964C -> 0x609663 = 0x17 (23) bytes -> "MUSICRNG_LevelSettings"   (22+NUL)
 *    0x609664 -> 0x60967B = 0x17 (23) bytes -> "MUSICRNG_LevelSettings"   (22+NUL)
 */
char  HEAVYLIFTERSHUTTLECAMERA_609598[]      = "HeavyLifterShuttleCamera";
char  AT_PT_01_6095B4[]                      = "AT_PT_01";
char  AT_PT_02_6095C0[]                      = "AT_PT_02";
char  AT_PT_03_6095CC[]                      = "AT_PT_03";
char  HEAVYLIFTERSHUTTLECAMERA_6095D8[]      = "HeavyLifterShuttleCamera";
char  FACILITYCAMERA_6095F4[]                = "FacilityCamera";
char  MUSICRNG_LEVELSETTINGS_609604[]        = "MUSICRNG_LevelSettings";
char  MUSICRNG_LEVELSETTINGS_60961C[]        = "MUSICRNG_LevelSettings";
char  MUSICRNG_LEVELSETTINGS_609634[]        = "MUSICRNG_LevelSettings";
char  MUSICRNG_LEVELSETTINGS_60964C[]        = "MUSICRNG_LevelSettings";
char  MUSICRNG_LEVELSETTINGS_609664[]        = "MUSICRNG_LevelSettings";

/* ------------------------------------------------------------------ */
/*  Level-11 per-mission scratch state -- reset by                      */
/*  game_Level11_Initialize_4E2F30, read/written by Tick_4E306E /        */
/*  UpdateEscortMusic_4E3775. EscortMusicTimer is a float countdown;     */
/*  the rest are one-shot flag/latch ints or small mode/target indices. */
/* ------------------------------------------------------------------ */
int   game_Level11_Flag22First_653B00        = 0;
int   game_Level11_FirstGoalDone_653B04      = 0;
int   game_Level11_EscortMusicMode_653B08    = 0;
int   game_Level11_ByteReg1Latch_653B0C      = 0;
int   game_Level11_MusicStartLatch_653B10    = 0;
float game_Level11_EscortMusicTimer_653B14   = 0.0f;
int   game_Level11_SpeechBusy_653B18         = 0;
int   game_Level11_AtPtNearLatch_653B1C      = 0;
int   game_Level11_EscortMusicRequest_653B20 = 0;
int   game_Level11_EscortMusicTarget_653B24  = 0;
int   game_Level11_ByteReg0Latch_653B28      = 0;
int   game_Level11_ReportInLatch_653B2C      = 0;
int   game_Level11_ThereTheyAreLatch_653B30  = 0;
int   game_Level11_FacilityCamLatch_653B34   = 0;
int   game_Level11_SeerdonIntroLatch_653B38  = 0;
int   game_Level11_GateDownLatch_653B3C      = 0;
int   game_Level11_Counter44Latch_653B40     = 0;
int   game_Level11_Flag124First_653B44       = 0;
