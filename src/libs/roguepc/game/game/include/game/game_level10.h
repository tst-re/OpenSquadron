#pragma once

/**
 * @file game_level10.h
 * @brief Level 10 (Battle Above Taloraan) mission script.
 *
 * Registers the Taloraan mission-event graph: the six Tibanna-gas-container
 * destruction cues (each bumps the shared gas-container counter, cnt99),
 * ambient "good shooting"/"good work" and civilian-warning dialogue tied to
 * counter/flag thresholds, the Bespin/Tibanna-gas flavor lines, and the
 * incoming-TIEs and bonus advanced-laser-upgrade cues. Lifecycle entry
 * points (Initialize/Restart/Finalize/Tick) follow the same shape as every
 * other @c game_LevelN_* mission script and are addressed by the
 * level-script dispatch table (aiSys_LevelFunctions_5E8738, owned by the aiSys module).
 *
 * Original source file: the level-10 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Level init: TIE laser turn rate 7.5 + 22 one-shot counter conditions.
 * @details Returns 0.
 */
int __cdecl game_Level10_Initialize_4E2AD0(void);
/**
 * @brief Level restart hook: no action.
 * @details Returns 0.
 */
int __cdecl game_Level10_Restart_4E2CB2(void);
/**
 * @brief Level finalize: SetFriendlySaves(1 - counter115).
 * @details Returns 0.
 */
int __cdecl game_Level10_Finalize_4E2CB9(void);
/**
 * @brief Taloraan per-frame hook (no latches, both checks run every frame): counter99 >= 6 (all six
 *        OnGasContainerN ran) -> mission complete + cue 541 (delay 0); counter51 >= 10 -> mission
 *        failed + cue 85 (delay 0).
 * @param dt Frame delta (unused).
 * @return 0.
 */
int __cdecl game_Level10_Tick_4E2CE1(float dt);

/* ------------------------------------------------------------------ */
/*  Ambient objective / fire-discipline dialogue.                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Dialogue: "Stick to the objectives!" (cue 287).
 */
void __cdecl game_Level10_CueStickToObjectives_4E2D2B(void);
/**
 * @brief Dialogue: "Check your fire!" (cue 535).
 */
void __cdecl game_Level10_CueCheckFireA_4E2D3D(void);
/**
 * @brief Dialogue: "Check your fire!" (cue 170).
 */
void __cdecl game_Level10_CueCheckFireB_4E2D4F(void);
/**
 * @brief Dialogue: "get back to base!" (cue 182).
 */
void __cdecl game_Level10_CueGetBackToBase_4E2D61(void);
/**
 * @brief Dialogue: "What are you doing?!!" (cue 196).
 */
void __cdecl game_Level10_CueWhatAreYouDoing_4E2D73(void);
/**
 * @brief Dialogue: "Check your fire!" (cue 170).
 */
void __cdecl game_Level10_CueCheckFireC_4E2D85(void);

/* ------------------------------------------------------------------ */
/*  Gas-container destruction cues (each cnt99++).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Gas container 1 destroyed (cue 542 + cnt99++).
 */
void __cdecl game_Level10_OnGasContainer1_4E2D97(void);
/**
 * @brief Gas container 2 destroyed (cue 541 + cnt99++).
 */
void __cdecl game_Level10_OnGasContainer2_4E2DB5(void);
/**
 * @brief Gas container 3 destroyed (cue 229 + cnt99++).
 */
void __cdecl game_Level10_OnGasContainer3_4E2DD3(void);
/**
 * @brief Gas container 4 destroyed (cue 542 + cnt99++).
 */
void __cdecl game_Level10_OnGasContainer4_4E2DF1(void);
/**
 * @brief Gas container 5 destroyed (cue 177 + cnt99++).
 */
void __cdecl game_Level10_OnGasContainer5_4E2E0F(void);
/**
 * @brief Gas container 6 destroyed (cue 541 + cnt99++).
 */
void __cdecl game_Level10_OnGasContainer6_4E2E2D(void);

/* ------------------------------------------------------------------ */
/*  Praise / civilian-warning / flavor dialogue.                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Dialogue: "Good shooting!" (cue 540).
 */
void __cdecl game_Level10_CueGoodShooting_4E2E4B(void);
/**
 * @brief Dialogue: "Good work!" (cue 601).
 */
void __cdecl game_Level10_CueGoodWork_4E2E5D(void);
/**
 * @brief Dialogue: "those are civilians!" (cue 236).
 */
void __cdecl game_Level10_CueCivilianWarningA_4E2E6F(void);
/**
 * @brief Dialogue: "lots of Imperial activity up here" (cue 238).
 */
void __cdecl game_Level10_CueImperialActivity_4E2E81(void);
/**
 * @brief Dialogue: "blue ones are civilian" (cue 359).
 */
void __cdecl game_Level10_CueCivilianWarningB_4E2E98(void);
/**
 * @brief Dialogue: "What are you doing?!!" (cue 196).
 */
void __cdecl game_Level10_CueCivilianWarningC_4E2EAA(void);
/**
 * @brief Dialogue: "This reminds me of Bespin" (cue 234).
 */
void __cdecl game_Level10_CueBespinFlavor_4E2EBC(void);
/**
 * @brief Dialogue: scanner trouble + "It's the Tibanna gas" (580/235).
 */
void __cdecl game_Level10_CueTibannaIntro_4E2ECE(void);
/**
 * @brief Dialogue: "Incoming TIEs" + swarm maneuver (582/237).
 */
void __cdecl game_Level10_CueIncomingTies_4E2EF4(void);

/* ------------------------------------------------------------------ */
/*  Bonus cue.                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Dialogue: "Advanced lasers!" (cue 345, bonus).
 */
void __cdecl game_Level10_CueLaserUpgrade_4E2F1A(void);

#ifdef __cplusplus
}
#endif
