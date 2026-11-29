#pragma once

/**
 * @file game_level1.h
 * @brief Level 1 (Barkhesh) mission script.
 *
 * Lifecycle hooks addressed by row 1 of the level table
 * (aiSys_LevelFunctions_5E8738) plus the condition callbacks registered by
 * the Initialize hook.
 *
 * Original source: the Level1 object file of the game module (its source file name is not known).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialize hook: clears the latches, plays the intro cues 47/256, registers the seven one-shot
 *        dialogue conditions.
 * @details @return 0.
 */
int __cdecl game_Level1_Initialize_4DF460(void);
/**
 * @brief Restart hook: does nothing.
 * @details @return 0.
 */
int __cdecl game_Level1_Restart_4DF55D(void);
/**
 * @brief Finalize hook: SetFriendlySaves(19 - (counter 40 + counter 13 + counter 41)).
 * @details @return 0.
 */
int __cdecl game_Level1_Finalize_4DF564(void);
/**
 * @brief Level 1 (Barkhesh) per-step hook.
 * @param dt Step time (not read).
 * @return Always 0.
 * @details Only while game_Level1_ResultLatch_653A74 == 0: counter 13 >= 5 -> mission failed, cue 80 (1
 *          s), latch = 1; then, in the same step and without re-testing the latch, flag 6 == 1 -> latch
 *          = 1, mission complete, secondary bit 1.
 */
int __cdecl game_Level1_Tick_4DF5A8(float dt);

/* ------------------------------------------------------------------ */
/*  Convoy-escort dialogue.                                            */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback (counter 13 >= 2): cue 11.
 */
void __cdecl game_Level1_CueWheresOurCover_4DF60D(void);
/**
 * @brief Condition callback (flag 7 == 1): cues 76/668 + MUSICRNG_ConvoyStart music.
 */
void __cdecl game_Level1_CueConvoyDepart_4DF61E(void);
/**
 * @brief Condition callback (counter 10 >= 1): cue 540.
 */
void __cdecl game_Level1_CueGoodShooting_4DF650(void);
/**
 * @brief Condition callback (counter 50 >= 1): cue 77.
 */
void __cdecl game_Level1_CueStayWithConvoy_4DF667(void);
/**
 * @brief Condition callback (flag 5 == 1): cue 504.
 */
void __cdecl game_Level1_CueWatchForFighters_4DF67B(void);
/**
 * @brief Condition callback (counter 13 >= 3): cue 556.
 */
void __cdecl game_Level1_CueConvoyFailing_4DF692(void);
/**
 * @brief Condition callback (flag 14 == 1): cues 540/77.
 */
void __cdecl game_Level1_CueRallyStayWithConvoy_4DF6A9(void);

#ifdef __cplusplus
}
#endif
