#pragma once

/**
 * @file game_level12.h
 * @brief Level 12 (Chandrila) mission script.
 *
 * Registers the Chandrila mission-event graph: the armored-train escort
 * (attack/damage dialogue + train-proximity music crossfade), the
 * inter-city AT-ST cutscene sequence (city segment -> AT-ST phase ->
 * city phase 2), and the train-arrival / inbound-fighters dialogue.
 * Lifecycle entry points (Initialize/Restart/Finalize/Tick) follow the
 * same shape as every other @c game_LevelN_* mission script and are
 * addressed by the level-script dispatch table (aiSys_LevelFunctions_5E8738,
 * owned by the aiSys module).
 *
 * Original source file: the level-12 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Level init: reset music state, CityTickEnabled = 1, TIE laser turn rate 7.5; registers 9
 *        conditions.
 * @details Returns 0.
 */
int __cdecl game_Level12_Initialize_4E3910(void);
/**
 * @brief Level restart hook: no action.
 * @details Returns 0.
 */
int __cdecl game_Level12_Restart_4E39FF(void);
/**
 * @brief Level finalize: SetFriendlySaves(4 - counter10).
 * @details Returns 0.
 */
int __cdecl game_Level12_Finalize_4E3A06(void);
/**
 * @brief Chandrila per-frame hook (no early exits, no latches): flag81 == 1, counter20 >= 7, counter31
 *        >= 3 -> each: mission failed + cues 93, 331; counter10 >= 4 -> mission failed + cue 464;
 *        counter32 >= 1 && counter30 >= 3 && flag97 == 1 -> mission complete; then, while
 *        CityTickEnabled, game_Level12_UpdateTrainProximityMusic_4E3CEE(dt).
 * @param dt Frame delta, forwarded to the music helper.
 * @return 0.
 */
int __cdecl game_Level12_Tick_4E3A2E(float dt);

/* ------------------------------------------------------------------ */
/*  Train-escort dialogue.                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Dialogue: "The train is under attack!" (55/282/191).
 */
void __cdecl game_Level12_CueTrainAttacked_4E3B2C(void);
/**
 * @brief Dialogue: "hovertrain looks real bad" (56/282).
 */
void __cdecl game_Level12_CueTrainDamaged_4E3B5E(void);

/* ------------------------------------------------------------------ */
/*  City / AT-ST cutscene sequence.                                    */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback: registers the 1.5 s OnCitySegment timer.
 */
void __cdecl game_Level12_ArmCitySegment_4E3B81(void);
/**
 * @brief Timer callback: camera City_Cam_01 + Seerdon cue 465 + music, stops the train music helper.
 */
void __cdecl game_Level12_OnCitySegment_4E3B98(void);
/**
 * @brief Condition callback: registers the 1.5 s OnAtStPhase timer.
 */
void __cdecl game_Level12_ArmAtStPhase_4E3BE8(void);
/**
 * @brief Timer callback: camera Camera_AT_ST + cue 714 + event song 3.
 */
void __cdecl game_Level12_OnAtStPhase_4E3BFF(void);
/**
 * @brief Condition callback: registers the 0.2 s OnCityPhase2 timer.
 */
void __cdecl game_Level12_ArmCityPhase2_4E3C2D(void);
/**
 * @brief Timer callback: camera City_Cam_02 + bombers cue 677 + event song 4.
 */
void __cdecl game_Level12_OnCityPhase2_4E3C44(void);

/* ------------------------------------------------------------------ */
/*  Train arrival / fighters / bonus.                                  */
/* ------------------------------------------------------------------ */

/**
 * @brief Dialogue: inbound fighters (486/598).
 */
void __cdecl game_Level12_CueInboundFighters_4E3C6F(void);
/**
 * @brief Condition callback: Train_Engine speed change to 0 over 2.0 s + secondary bit 1.
 */
void __cdecl game_Level12_OnTrainReachedDest_4E3C92(void);
/**
 * @brief Dialogue: enemy fighters (171/283).
 */
void __cdecl game_Level12_CueEnemyFighters_4E3CB7(void);
/**
 * @brief Dialogue: "advanced bombs!" (cue 662, bonus).
 */
void __cdecl game_Level12_CueBombsUpgrade_4E3CDA(void);
/**
 * @brief Chandrila music helper: train proximity.
 * @param dt Frame delta in seconds.
 * @details Probe box: counter120 == 0 -> Train_Cargo_02; else counter121 == 0 -> Train_Cargo_01; else
 *          Train_Engine (distance stored as float). distance < 20.0 or NaN: if !TrainMusicLatch ->
 *          latch = 1 and TriggerMusicEnter("MUSICRNG_LevelSettings", 1); TrainMusicTimer = 10.0.
 *          Otherwise, while latched: TrainMusicTimer -= dt; at <= 0 (or NaN) latch = 0 and
 *          TriggerMusicEnter("MUSICRNG_LevelSettings", 0).
 */
void __cdecl game_Level12_UpdateTrainProximityMusic_4E3CEE(float dt);

#ifdef __cplusplus
}
#endif
