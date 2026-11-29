#pragma once

/**
 * @file game_level13.h
 * @brief Level 13 (Sullust) mission script.
 *
 * Registers the transmitter/proton-upgrade dialogue conditions and the
 * 12-transmitter capacitor-destruction cutscene. Lifecycle entry points
 * (Initialize/Restart/Finalize/Tick) follow the same shape as every other
 * @c game_LevelN_* mission script and are addressed by the level-script
 * dispatch table (aiSys_LevelFunctions_5E8738, owned by the aiSys module).
 *
 * Original source file: the level-13 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Level init: clears the cutscene latch, TIE laser turn rate 7.5; registers the transmitter-down
 *        + proton-upgrade conditions.
 * @details Returns 0.
 */
int __cdecl game_Level13_Initialize_4E3DD0(void);
/**
 * @brief Level restart hook: no action.
 * @details Returns 0.
 */
int __cdecl game_Level13_Restart_4E3E18(void);
/**
 * @brief Level finalize hook: no action (no friendly-saves call).
 * @details Returns 0.
 */
int __cdecl game_Level13_Finalize_4E3E1F(void);
/**
 * @brief Sullust per-frame hook: counter60 >= 1 -> mission complete (every frame, no latch); counter50
 *        == 12 once (CapacitorCutsceneLatch) -> camera Camera_01, secondary bit 1, cues 245 (0), 370
 *        (0.5), TriggerMusicEnter("MUSICRNG_LevelSettings", 0), event song 3.
 * @param dt Frame delta (unused).
 * @return 0.
 */
int __cdecl game_Level13_Tick_4E3E26(float dt);

/* ------------------------------------------------------------------ */
/*  Dialogue.                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback: cue 369 ("Okay, that's one.
 * @details You know what to look for").
 */
void __cdecl game_Level13_CueTransmitterDown_4E3EB4(void);
/**
 * @brief Condition callback: cue 754 (seeker-torpedo pickup line).
 */
void __cdecl game_Level13_CueProtonUpgrade_4E3EC6(void);

#ifdef __cplusplus
}
#endif
