#pragma once

/**
 * @file game_level0.h
 * @brief Level 0 (Mos Eisley) mission script.
 *
 * Lifecycle hooks addressed by row 0 of the level table
 * (aiSys_LevelFunctions_5E8738) plus the condition callbacks registered by
 * the Initialize hook.
 *
 * Original source: the Level0 object file of the game module (its source file name is not known).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialize hook: clears the script latches, sets flags 97/98/5/60, registers the two one-shot
 *        conditions, primary bits 1..4.
 * @details @return 0.
 */
int __cdecl game_Level0_Initialize_4DEC60(void);
/**
 * @brief Restart hook: does nothing.
 * @details @return 0.
 */
int __cdecl game_Level0_Restart_4DED52(void);
/**
 * @brief Level 0 (Mos Eisley) per-step hook.
 * @param dt Step time (not read).
 * @return Always 0.
 */
int __cdecl game_Level0_Tick_4DED59(float dt);
/**
 * @brief Finalize hook: SetFriendlySaves(51 - (counter 2 + counter 3)).
 * @details @return 0.
 */
int __cdecl game_Level0_Finalize_4DF3D7(void);

/* ------------------------------------------------------------------ */
/*  Dialogue / mission counter.                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback (counter 20 >= 1): cues 622, 328, 624.
 */
void __cdecl game_Level0_CueR2Chatter_4DF40F(void);
/**
 * @brief Condition callback (counter 1 >= 21): counter 115 = 6.
 */
void __cdecl game_Level0_SetMissionCounter_4DF44A(void);

#ifdef __cplusplus
}
#endif
