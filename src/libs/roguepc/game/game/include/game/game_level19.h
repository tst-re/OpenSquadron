#pragma once

/**
 * @file game_level19.h
 * @brief Level 19 (LucasArts logo) mission script.
 *
 * The LucasArts logo "level" is a non-interactive splash; all lifecycle
 * hooks have empty bodies. Present for parity with the level-script
 * dispatch table (aiSys_LevelFunctions_5E8738, owned by the aiSys module).
 *
 * Original source file: the level-19 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Level init: empty body, returns 0.
 */
int __cdecl game_Level19_Initialize_4E5DE0(void);
/**
 * @brief Level restart hook: empty body, returns 0.
 */
int __cdecl game_Level19_Restart_4E5DE7(void);
/**
 * @brief Level finalize hook: empty body, returns 0.
 */
int __cdecl game_Level19_Finalize_4E5DEE(void);
/**
 * @brief Per-frame hook: empty body, returns 0.
 */
int __cdecl game_Level19_Tick_4E5DF5(float dt);

#ifdef __cplusplus
}
#endif
