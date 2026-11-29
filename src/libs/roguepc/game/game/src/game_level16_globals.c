/**
 * @file game_level16_globals.c
 * @brief New globals + reconstructed string constants backing the
 *        Level 16 (Beggar's Canyon) mission script (game_level16.c).
 *
 * Every global here is genuinely absent from the rest of the reimpl tree
 * (verified against both the per-module slice and the master pseudocode
 * export before naming). The CAMERA_WIN_ / CAMERA_LOSE_ cutscene-camera
 * names are already owned by camera.lib and are NOT redefined here -- see
 * the `extern`-only declarations in game_level16_internal.h.
 *
 * Original source file: the level-16 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 *
 * Anchor-name string constant. It comes out blank in the master data export
 * (a leading NUL truncates the array); the content is read back
 * byte-for-byte out of the retail image, case included. This literal lives in .data
 * (0x6098A4 -> file offset 0x2080A4; .data starts at VA 0x5E8000) and spells
 * MUSICRNG in screaming case. Do not "correct" the casing.
 *   0x6098A4 -> 0x6098BA = 0x17 (23) bytes -> "MUSICRNG_LevelSettings" (22+NUL)
 * The eight camera literals at 0x609844..0x609898 are camera.lib-owned and
 * likewise live in .data.
 */

#include "internal/game_level16_internal.h"

char MUSICRNG_LEVELSETTINGS_6098A4[] = "MUSICRNG_LevelSettings";

/* ------------------------------------------------------------------ */
/*  Level-16 per-mission scratch state -- reset by                      */
/*  game_Level16_Initialize_4E4F40, read/written by Tick_4E4FA5 /        */
/*  ResetOobLatch_4E54A0 / UpdateRaceMusic_4E54AF. State5 is the         */
/*  route-select index (0=undetermined, 1=Zev, 2=Dack, 3=Wedge);         */
/*  OutOfBoundsLatch gates the anti-cheat cue + counter bump. State0 is   */
/*  NOT a dialogue latch -- it is the one-shot for QueueEventSong. The    */
/*  others latch one branch each: State1 the intro, State2 flag 20,       */
/*  State7 flag 21, State3 flag 22 (that ordering is correct despite      */
/*  reading like a typo), State4 the whole result table.                  */
/* ------------------------------------------------------------------ */
int game_Level16_State0_653BA8         = 0;
int game_Level16_State1_653BAC         = 0;
int game_Level16_State2_653BB0         = 0;
int game_Level16_State3_653BB4         = 0;
int game_Level16_State4_653BB8         = 0;
int game_Level16_State5_653BBC         = 0;
int game_Level16_OutOfBoundsLatch_653BC0 = 0;
int game_Level16_State7_653BC4         = 0;
