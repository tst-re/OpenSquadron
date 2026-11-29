#pragma once

/**
 * @file game_level14.h
 * @brief Level 14 (Seerdon's Revenge) mission script.
 *
 * Sets 29 game-system flags at init, relays objective flags every frame,
 * and runs a float-reg-7 timed speech queue: bacta / civilian loss
 * warnings, the Moff Seerdon entrance and taunt, and five lines keyed to
 * the life count of the MOFF_SEERDON box. Lifecycle entry points
 * (Initialize/Restart/Finalize/Tick) follow the same shape as every other
 * @c game_LevelN_* mission script and are addressed by the level-script
 * dispatch table (aiSys_LevelFunctions_5E8738, owned by the aiSys module).
 *
 * Original source file: the level-14 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Level init: clears the latches, sets 29 game-system flags to 1, float reg 7 = 4.0, TIE laser
 *        turn rate 7.5.
 * @details Returns 0.
 */
int __cdecl game_Level14_Initialize_4E3EE0(void);
/**
 * @brief Level restart hook: no action.
 * @details Returns 0.
 */
int __cdecl game_Level14_Restart_4E40F7(void);
/**
 * @brief Seerdon's Revenge per-frame hook.
 * @param dt Frame delta (unused).
 * @return 0.
 */
int __cdecl game_Level14_Tick_4E40FE(float dt);
/**
 * @brief Finalize: SetFriendlySaves(59 - (counter30 + counter31)).
 * @details Returns 0.
 */
int __cdecl game_Level14_Finalize_4E49F4(void);

#ifdef __cplusplus
}
#endif
