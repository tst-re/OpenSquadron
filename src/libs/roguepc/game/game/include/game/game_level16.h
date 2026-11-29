#pragma once

/**
 * @file game_level16.h
 * @brief Level 16 (Beggar's Canyon) mission script.
 *
 * Drives the 1-on-1 race result dispatch (rival/route flags 7/8/9, result
 * flags 3..6 picking the win/lose cutscene and the friendly-saves value), an
 * anti-cheat out-of-bounds latch, and the per-route race music selection
 * helper. Lifecycle entry points (Initialize/Restart/Finalize/Tick) follow
 * the same shape as every other @c game_LevelN_* mission script and are
 * addressed by the level-script dispatch table (aiSys_LevelFunctions_5E8738,
 * owned by the aiSys module).
 *
 * Original source file: the level-16 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Level init: clears the eight level globals; no conditions or timers.
 * @details Returns 0.
 */
int __cdecl game_Level16_Initialize_4E4F40(void);
/**
 * @brief Level restart hook: empty body.
 * @details Returns 0.
 */
int __cdecl game_Level16_Restart_4E4F97(void);
/**
 * @brief Level finalize hook: empty body (the Tick sets the friendly saves).
 * @details Returns 0.
 */
int __cdecl game_Level16_Finalize_4E4F9E(void);
/**
 * @brief Beggar's Canyon per-frame hook: race result table.
 * @param dt Frame delta, forwarded to the music helper.
 * @return 0.
 */
int __cdecl game_Level16_Tick_4E4FA5(float dt);

/* ------------------------------------------------------------------ */
/*  Anti-cheat timer / race music.                                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Timer callback: reset the out-of-bounds latch.
 */
void __cdecl game_Level16_ResetOobLatch_4E54A0(void);
/**
 * @brief Beggar's Canyon race music.
 * @param dt Pushed by the Tick (0x4E5490), never read.
 * @details While State5 == 0: State5 = 1 on flag 9, else 2 on flag 8, else 3 on flag 7, then
 *          MUSICRNG_LevelSettings enter State5 (0 again next frame if no flag is set). Once State5 != 0
 *          and State0 == 0: flag 3 -> State0 = 1, mission_QueueEventSong_40BBAA(0); else State4 != 0 ->
 *          State0 = 1, QueueEventSong(1).
 */
void __cdecl game_Level16_UpdateRaceMusic_4E54AF(float dt);

#ifdef __cplusplus
}
#endif
