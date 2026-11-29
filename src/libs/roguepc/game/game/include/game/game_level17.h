#pragma once

/**
 * @file game_level17.h
 * @brief Level 17 (Death Star) mission script.
 *
 * Registers the Death Star trench-run mission-event graph: the Han/Chewie
 * Millennium Falcon assist cutscene, the altitude failure check of the
 * Tick, and the "big thing" / wingman-hit / more-fighters /
 * incoming-TIEs / lost-Rogue-Nine / Wedge-hit / fire-torpedoes dialogue
 * cues. Lifecycle entry points (Initialize/Restart/Finalize/Tick) follow
 * the same shape as every other @c game_LevelN_* mission script and are
 * addressed by the level-script dispatch table (aiSys_LevelFunctions_5E8738,
 * owned by the aiSys module).
 *
 * Original source file: the level-17 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Level init: TIE laser turn rate 7.5 + eight one-shot flag conditions.
 * @details Returns 0.
 */
int __cdecl game_Level17_Initialize_4E5570(void);
/**
 * @brief Level restart hook: empty body.
 * @details Returns 0.
 */
int __cdecl game_Level17_Restart_4E562C(void);
/**
 * @brief Level finalize: SetFriendlySaves(-(cnt128 + cnt128)), clamped to 0 for any non-negative
 *        counter.
 * @details Returns 0.
 */
int __cdecl game_Level17_Finalize_4E5633(void);
/**
 * @brief Death Star per-frame hook: active-craft altitude < -0.3 (double) or NaN, and flag 100 == 0 ->
 *        flag 100 = 1, cnt101 += 1, mission failed, cues 696 and 496 (0.0 s), return without the next
 *        check.
 * @param dt Frame delta (unused).
 * @return 0.
 * @details Otherwise flag 10 == 1 -> mission complete.
 */
int __cdecl game_Level17_Tick_4E566E(float dt);

/* ------------------------------------------------------------------ */
/*  Han/Chewie assist cutscene.                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback: Han/Chewie assist cutscene, camera Cam_01 + dialogue (141/317/1/2/3/319) +
 *        music.
 */
void __cdecl game_Level17_HanChewieCutscene_4E56E8(void);

/* ------------------------------------------------------------------ */
/*  Dialogue cues.                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback: "Look at the size of that thing!" (692/322/486/282).
 */
void __cdecl game_Level17_CueBigThing_4E575D(void);
/**
 * @brief Condition callback: "Help me out here" / "I'm hit" (147/150).
 */
void __cdecl game_Level17_CueWingmanHit_4E57A1(void);
/**
 * @brief Condition callback: more fighters inbound (491/428).
 */
void __cdecl game_Level17_CueMoreFighters_4E57C7(void);
/**
 * @brief Condition callback: incoming TIEs (582/282).
 */
void __cdecl game_Level17_CueIncomingTies_4E57ED(void);
/**
 * @brief Condition callback: "We just lost Rogue Nine!" (cue 558).
 */
void __cdecl game_Level17_CueLostRogueNine_4E5813(void);
/**
 * @brief Condition callback: "They got my stabilizer" / "I'm out" (503/499).
 */
void __cdecl game_Level17_CueWedgeHit_4E582A(void);
/**
 * @brief Condition callback: "Fire proton torpedoes!" (cue 537).
 */
void __cdecl game_Level17_CueFireTorpedoes_4E584D(void);

#ifdef __cplusplus
}
#endif
