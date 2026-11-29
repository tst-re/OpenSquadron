#pragma once

/**
 * @file game_level8.h
 * @brief Level 8 (Rescue on Kessel) mission script.
 *
 * Lifecycle hooks addressed by row 8 of the level table
 * (aiSys_LevelFunctions_5E8738), the condition callbacks registered by the
 * Initialize hook and the proximity-music helpers.
 *
 * Original source: the Level8 object file of the game module (its source file name is not known).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 8 (Rescue on Kessel, train level) Initialize hook: clears all latches and the music
 *        timer, registers 4 conditions.
 */
int __cdecl game_Level8_Initialize_4E1D90(void);
/**
 * @brief Level 8 Restart hook: music timer = 0, TrainMusicState = 0,
 *        TriggerMusicLeave("MUSICRNG_LevelSettings", 0).
 */
int __cdecl game_Level8_Restart_4E1E42(void);
/**
 * @brief Level 8 Finalize hook: friendly saves = 6 - counter 6.
 */
int __cdecl game_Level8_Finalize_4E1E70(void);
/**
 * @brief Level 8 Tick hook: train / convoy proximity cues, two fail paths, completion, then the
 *        proximity music update.
 * @param dt frame delta, forwarded to UpdateTrainProximityMusic.
 * @return 0.
 */
int __cdecl game_Level8_Tick_4E1E98(float dt);

/* ------------------------------------------------------------------ */
/*  Dialogue.                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 8 condition callback (flag 10 == 1): immediate cue 263.
 */
void __cdecl game_Level8_CueAmbientChatter_4E20A7(void);
/**
 * @brief Level 8 condition callback (flag 12 == 1): immediate cue 204 "Watch for enemy fighters".
 */
void __cdecl game_Level8_CueWatchFighters_4E20B9(void);
/**
 * @brief Level 8 condition callback (flag 14 == 1): immediate cue 228 (the hovertrain will escape).
 */
void __cdecl game_Level8_CueTrainEscaping_4E20CB(void);
/**
 * @brief Level 8 condition callback (counter 5 >= 2): cues 620, 348 (train slowing) and train_1_engine
 *        speed 0.5 over 5.0 s.
 */
void __cdecl game_Level8_CueTrainSlowing_4E20DD(void);

/* ------------------------------------------------------------------ */
/*  Proximity-music helpers.                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 8 helper: TrainMusicState = 0, TrainMusicArmed = 0.
 */
void __cdecl game_Level8_ResetTrainMusicState_4E2119(void);
/**
 * @brief Level 8 helper: cargo-proximity music switch, active once TrainMusicArmed is set.
 * @param dt frame delta in seconds.
 */
void __cdecl game_Level8_UpdateTrainProximityMusic_4E2132(float dt);

#ifdef __cplusplus
}
#endif
