#pragma once

/**
 * @file game_level_unused.h
 * @brief Unreferenced level-script hook set (0x4E5C60..0x4E5DDE).
 *
 * A complete level-script object file -- Initialize/Restart/Finalize/Tick
 * plus three callbacks and one state global -- that nothing in the image
 * references: no code or data reference to its four hooks exists, and
 * aiSys_LevelFunctions_5E8738 has 20 rows whose row 19 points to the empty
 * Level 19 hooks at 0x4E5DE0. The set is therefore NOT entered into the
 * port's level table either. The level it scripts is not identified: it
 * plays no speech, sets no camera and names no box.
 *
 * Original source file: an unreferenced level-script object file between
 * level 18 and level 19 (its own translation unit; the source file name is
 * not recorded in the binary).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Init: registers SetFlagRange10To24 on flag 1 == 1, clears OutcomeLatch.
 * @details Returns 0.
 */
int __cdecl game_LevelUnused_Initialize_4E5C60(void);
/**
 * @brief Restart hook: empty body.
 * @details Returns 0.
 */
int __cdecl game_LevelUnused_Restart_4E5CB6(void);
/**
 * @brief Finalize hook: empty body.
 * @details Returns 0.
 */
int __cdecl game_LevelUnused_Finalize_4E5CBD(void);
/**
 * @brief Per-frame hook.
 * @param dt Frame delta (unused).
 * @return 0 (xor eax,eax).
 * @details Only while OutcomeLatch == 0: - cnt1 == 37 and cnt2 == 15: latch = 1, MUSICRNG_LevelSettings
 *          enter 0, QueueEventSong(0), 5.5 s timer -> SignalComplete; - else cnt1 == 37 (read again)
 *          and flag 4 == 1: latch = 1, music enter 0, QueueEventSong(1), 4.5 s timer -> SignalFailed; -
 *          then flag 3 == 0, cnt3 > 0 and cnt3 == 15 - cnt2 (cnt3 read before cnt2) -> flag 3 = 1.
 */
int __cdecl game_LevelUnused_Tick_4E5CC4(float dt);

/* ------------------------------------------------------------------ */
/*  Callbacks.                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback (flag 1 == 1): game-system flags 10..24 = 1.
 */
void __cdecl game_LevelUnused_SetFlagRange10To24_4E5C86(void);
/**
 * @brief Timer callback (5.5 s): mission_SignalMissionComplete_40B4CC.
 */
void __cdecl game_LevelUnused_SignalComplete_4E5DCB(void);
/**
 * @brief Timer callback (4.5 s): mission_SignalMissionFailed_40B4AD.
 */
void __cdecl game_LevelUnused_SignalFailed_4E5DD5(void);

#ifdef __cplusplus
}
#endif
