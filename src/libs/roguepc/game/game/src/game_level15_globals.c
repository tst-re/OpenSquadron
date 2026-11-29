/**
 * @file game_level15_globals.c
 * @brief New globals + reconstructed string constants backing the
 *        Level 15 (Calamari) mission script (game_level15.c).
 *
 * Every global here is genuinely absent from the rest of the reimpl tree
 * (verified against both the per-module slice and the master pseudocode
 * export before naming).
 *
 * Original source file: the level-15 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#include "internal/game_level15_internal.h"

/* ------------------------------------------------------------------ */
/*  .rdata string constants -- blank in the decompiler split data slice but
 *  confirmed verbatim in the master pseudocode export (decompiler-resolved
 *  string literals, Rogue Squadron.EXE.c lines 79781-79787):
 *    char DEV_SOUTH_6097CC[] = "Dev_South";
 *    char DEV_SOUTH_6097D8[] = "Dev_South";
 *    char DEV_NORTH_6097E4[] = "Dev_North";
 *    char DEV_EAST_6097F0[] = "Dev_East";
 *    char MUSICRNG_LEVELSETTINGS_6097FC[] = "MUSICRNG_LevelSettings";
 *    char MUSICRNG_LEVELSETTINGS_609814[] = "MUSICRNG_LevelSettings";
 *    char MUSICRNG_LEVELSETTINGS_60982C[] = "MUSICRNG_LevelSettings";
 */
char DEV_SOUTH_6097CC[]                    = "Dev_South";
char DEV_SOUTH_6097D8[]                    = "Dev_South";
char DEV_NORTH_6097E4[]                    = "Dev_North";
char DEV_EAST_6097F0[]                     = "Dev_East";
char MUSICRNG_LEVELSETTINGS_6097FC[]       = "MUSICRNG_LevelSettings";
char MUSICRNG_LEVELSETTINGS_609814[]       = "MUSICRNG_LevelSettings";
char MUSICRNG_LEVELSETTINGS_60982C[]       = "MUSICRNG_LevelSettings";

/* ------------------------------------------------------------------ */
/*  Level-15 per-mission scratch state. DevMusicTimer is a float        */
/*  countdown; the rest are int one-shot latches / mode flags used by   */
/*  game_Level15_Initialize_4E4A30 / Tick_4E4B7A /                      */
/*  UpdateDevastatorMusic_4E4E09 / OnDevastatorDown_4E4F27.              */
/* ------------------------------------------------------------------ */
int   game_Level15_State0_653B94       = 0;
int   game_Level15_State1_653B98       = 0;
float game_Level15_DevMusicTimer_653B9C = 0.0f;
int   game_Level15_DevMusicMode_653BA0  = 0;
int   game_Level15_State4_653BA4       = 0;
