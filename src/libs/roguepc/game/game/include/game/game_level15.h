#pragma once

/**
 * @file game_level15.h
 * @brief Level 15 (Calamari) mission script.
 *
 * Registers the Calamari (World Devastators) mission-event graph: the
 * loss-counter failure scaled by difficulty index, devastator dialogue /
 * objective cues, and the devastator-proximity music helper (measures the
 * first surviving devastator of Dev_South / Dev_North / Dev_East). Lifecycle
 * entry points (Initialize/Restart/Finalize/Tick) follow the same shape as
 * every other @c game_LevelN_* mission script and are addressed by the
 * level-script dispatch table (aiSys_LevelFunctions_5E8738, owned by the aiSys module).
 *
 * Original source file: the level-15 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Level init: clears the five level globals, registers ten one-shot conditions.
 * @details Returns 0.
 */
int __cdecl game_Level15_Initialize_4E4A30(void);
/**
 * @brief Level restart hook: no action.
 * @details Returns 0.
 */
int __cdecl game_Level15_Restart_4E4B3B(void);
/**
 * @brief Level finalize: SetFriendlySaves(92 - (cnt1 + cnt5)).
 * @details Returns 0.
 */
int __cdecl game_Level15_Finalize_4E4B42(void);
/**
 * @brief Calamari per-frame hook.
 * @param dt Frame delta, forwarded to the music helper.
 * @return 0.
 */
int __cdecl game_Level15_Tick_4E4B7A(float dt);

/* ------------------------------------------------------------------ */
/*  Dialogue cues.                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback: "Whoa, that got him" (cue 508) + flag7.
 */
void __cdecl game_Level15_CueDevastatorHit_4E4D61(void);
/**
 * @brief Condition callback: "More fighters, inbound" (cue 491) + flag6.
 */
void __cdecl game_Level15_CueMoreFighters_4E4D7F(void);
/**
 * @brief Condition callback: "Another victory for Rogue Squadron" (cue 560).
 */
void __cdecl game_Level15_CueVictory_4E4D9D(void);
/**
 * @brief Condition callback: "take out the leg-jets / destroy the legs" (687/688).
 */
void __cdecl game_Level15_CueDestroyLegs_4E4DAF(void);
/**
 * @brief Condition callback: "Devastators are getting close to the city!" (cue 72).
 */
void __cdecl game_Level15_CueDevastatorsNearCity_4E4DD2(void);
/**
 * @brief Condition callback: "Weapons malfunction" (cue 659).
 */
void __cdecl game_Level15_CueWeaponsMalfunction_4E4DE1(void);
/**
 * @brief Condition callback: "Inbound fighters" (cue 186).
 */
void __cdecl game_Level15_CueInboundFighters_4E4DF5(void);

/* ------------------------------------------------------------------ */
/*  World-Devastator proximity music.                                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Calamari devastator-proximity music.
 * @param dt Frame delta.
 * @details Picks the first devastator still alive by the cascade cnt120 == 0 -> Dev_South, cnt121 == 0
 *          -> Dev_North, cnt122 == 0 -> Dev_East and stores its distance as a float. When all three
 *          counters are non-zero: if DevMusicMode != 2, mode = 2 and MUSICRNG_LevelSettings enter 2;
 *          nothing else. Otherwise: - distance < 30.0 or NaN: if mode != 1, mode = 1 and music enter 1;
 *          DevMusicTimer = 6.0 every such frame; - else, if mode == 1: DevMusicTimer -= dt; when
 *          !(timer > 0.0) mode = 0 and music enter 0.
 */
void __cdecl game_Level15_UpdateDevastatorMusic_4E4E09(float dt);
/**
 * @brief Condition callback: DevMusicTimer = 0 when a devastator falls (cnt120/121/122).
 */
void __cdecl game_Level15_OnDevastatorDown_4E4F27(void);

#ifdef __cplusplus
}
#endif
