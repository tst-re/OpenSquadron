#pragma once

/**
 * @file game_level_unused_internal.h
 * @brief Cross-lib forward declarations + local data consumed by
 *        game_level_unused.c / game_level_unused_globals.c.
 *
 * The mission-script API (flag / counter registration, music cues, outcome
 * signals) comes from mission.lib's public header mission/mission.h,
 * included below; this header adds the declarations local to the
 * unreferenced level-script set only.
 *
 * Internal-only header -- do not move to @c include/game/.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  mission.lib public API.                                            */
/* ------------------------------------------------------------------ */
#include "mission/mission.h"

/* ------------------------------------------------------------------ */
/*  Music-range name literals (two copies in .data, one per Tick        */
/*  outcome branch); defined in game_level_unused_globals.c.            */
/* ------------------------------------------------------------------ */
extern char MUSICRNG_LEVELSETTINGS_6099E0[];
extern char MUSICRNG_LEVELSETTINGS_6099F8[];

/* ------------------------------------------------------------------ */
/*  State, defined in game_level_unused_globals.c.                      */
/* ------------------------------------------------------------------ */
extern int game_LevelUnused_OutcomeLatch_653BD8; /* 0x653BD8 -- Tick: complete/fail outcome one-shot latch */

#ifdef __cplusplus
}
#endif
