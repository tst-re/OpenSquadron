#pragma once

/**
 * @file game_level6.h
 * @brief Level 6 (Imperial Construction Yards) mission script.
 *
 * Lifecycle hooks addressed by row 6 of the level table
 * (aiSys_LevelFunctions_5E8738) plus the condition callbacks registered by the
 * Initialize hook.
 *
 * Original source: the Level6 object file of the game module (its source file name is not known).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 6 (Imperial Construction Yards) Initialize hook: TIE laser turn rate 15.0, registers 4
 *        conditions.
 */
int __cdecl game_Level6_Initialize_4E1530(void);
/**
 * @brief Level 6 Restart hook: no per-restart state.
 */
int __cdecl game_Level6_Restart_4E1598(void);
/**
 * @brief Level 6 Finalize hook: does nothing (no SetFriendlySaves call).
 */
int __cdecl game_Level6_Finalize_4E159F(void);
/**
 * @brief Level 6 Tick hook (dt unused).
 * @param dt frame delta (ignored).
 * @return 0 on every path.
 * @details 1) any of counters 34..39 == 1 (tested in that order) -> SignalMissionFailed, cue 101,
 *          return 0 at once (rest skipped). 2) counter 98 == 6 and flag 98 == 0 -> flag 98 = 1, counter
 *          99 += 1, cue 100, secondary bit 1. 3) counter 50 == 4 and flag 99 == 0 -> flag 99 = 1,
 *          counter 99 += 1. 4) flag 40 == 1 -> secondary bit 2; flag 125 == 1 -> secondary bit 3 (every
 *          frame). 5) counter 99 == 2 and flag 11 == 0 -> flag 11 = 1, SignalMissionComplete.
 */
int __cdecl game_Level6_Tick_4E15A6(float dt);

/* ------------------------------------------------------------------ */
/*  Dialogue / music.                                                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 6 condition callback (counter 20 >= 1): cues 99 (1.0 s) and 257 "Form up" (1.6 s).
 */
void __cdecl game_Level6_CueTakeOutScanners_4E176B(void);
/**
 * @brief Level 6 condition callback (counter 21 >= 1): immediate cue 336 (too close to the scanners).
 */
void __cdecl game_Level6_CueNearScanners_4E1791(void);
/**
 * @brief Level 6 condition callback (counter 13 >= 1): immediate cue 662 (advanced bombs upgrade).
 */
void __cdecl game_Level6_CueBombsUpgrade_4E17A3(void);
/**
 * @brief Level 6 condition callback (flag 127 == 1): TriggerMusicEnter("MUSICRNG_LevelSettings", 0).
 */
void __cdecl game_Level6_EnterLevelMusic_4E17B5(void);

#ifdef __cplusplus
}
#endif
