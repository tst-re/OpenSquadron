/**
 * @file mission_globals.c
 * @brief mission.lib-owned data: the mission-script runtime state banks.
 *
 * Storage for the mission-script state banks at their EXE addresses (
 * object file 0x40B280..0x40BBBB; the source file name is unknown (no assert strings)).
 *
 * Each global here has exactly one definition in the app; other libraries
 * reach them through mission.h or their own extern declarations.
 */

#include <stdint.h>
#include <math.h>
#include <assert.h>

#include "internal/mission_internal.h"

/* TIE primary-laser homing turn rate (set by mission_SetTieLaserTurnRate_40BB39,
 * reset to 0.5f by weapons_InitModule_4C632F). */
/*
 * Load-image note: the globals in this block have EXE virtual addresses at
 * or past the .data section's raw-data end (0x645C00), so the loader
 * zero-fills them at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/fonts/src/fonts_glyph.c for the documented precedent.
 */
float mission_TieLaserTurnRate_70406C = 0.0f;

/* byte register bank: zero at load, slots 0..5 set to 1 at level load. */
/* 8 bytes (0x7041C0..0x7041C7): the decompiler slice split this into mission_ByteRegs
 * [3] + byte_7041C3[1] + padding, but worldObjects_LoadLevelModels memsets 6
 * bytes across the whole region (a definite overrun of a [3] array -- MSVC
 * C4789 under Release LTCG). Size it to the full region so the write fits. */
uint8_t mission_ByteRegs_7041C0[8] = { 0 };

/* 0x7041DE is not a mission.lib global: it is mission_run_stats.friendlySaves
 * at mission_RunStats_7041D0 + 0x0E, defined by game.lib (game_frontend.c).
 * mission_SetFriendlySaves_40B4FC writes it through that object. */

/* secondary / primary objective bit bytes (zero at load). */
/* mission_SecondaryFlagBits_704945, mission_PrimaryFlagBits_704946: fields of game_SessionState_704940
 * (game/level_state.h), defined in game_state_block.c. */

/* float timer registers: zeroed at level init, += dt every mission tick. */
float mission_FloatRegs_704D00[8] = { 0 };

/* pause gate and per-frame mode flags (zero at load). */
int      mission_PauseFlag_704D28 = 0;
uint32_t mission_ModeFlags_704D38 = 0;

/* fresh-entry flag: 1 on frontend entry, 0 on restart after a failure. */
uint8_t mission_FreshEntryFlag_704FEC = 0;

/* counter bank (129 slots, slot 0 is a sentinel; 1..128 cleared at level init). */
int mission_Counters_70525C[129] = { 0 };

/* game-system flag bank (129 slots, slot 0 is a sentinel; 1..128 cleared at level init). */
uint8_t mission_GameSystemFlags_70547F[129] = { 0 };

/* The gameEvents module lives in gameEvents.c (same library). */
