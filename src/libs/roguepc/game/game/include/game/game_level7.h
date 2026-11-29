#pragma once

/**
 * @file game_level7.h
 * @brief Level 7 (Kile II) mission script.
 *
 * Lifecycle hooks addressed by row 7 of the level table
 * (aiSys_LevelFunctions_5E8738).
 *
 * Original source: the Level7 object file of the game module (its source file name is not known).
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Level 7 (Assault on Kile II) Initialize hook: clears the 5 cutscene latches, TIE laser turn
 *        rate 7.5.
 */
int __cdecl game_Level7_Initialize_4E17D0(void);
/**
 * @brief Level 7 Restart hook: no per-restart state.
 */
int __cdecl game_Level7_Restart_4E1816(void);
/**
 * @brief Level 7 Finalize hook: friendly saves = 0 - (counter 128 + counter 128).
 */
int __cdecl game_Level7_Finalize_4E181D(void);
/**
 * @brief Level 7 Tick hook (dt unused): three objective flags 97/98/99 feed counter 99; complete at
 *        counter 99 >= 3.
 * @param dt frame delta (ignored).
 * @return 0.
 */
int __cdecl game_Level7_Tick_4E1858(float dt);

#ifdef __cplusplus
}
#endif
