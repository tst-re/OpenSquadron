#pragma once

/**
 * @file game_level11.h
 * @brief Level 11 (Fest) mission script.
 *
 * Registers the Fest mission-event graph: the fighter-warning / proton-
 * upgrade dialogue (registered via mission_RegisterCondition_40B526 from
 * game_Level11_Initialize_4E2F30), the per-frame float-reg-7 step-timed
 * escort state machine (squadron check-in, AT-PT arrival, gate-down, Moff
 * Seerdon intro), and the escort-progress music crossfade helper.
 * Lifecycle entry points (Initialize/Restart/Finalize/Tick) follow the
 * same shape as every other @c game_LevelN_* mission script and are
 * addressed by the level-script dispatch table (aiSys_LevelFunctions_5E8738,
 * owned by the aiSys module).
 *
 * Original source file: the level-11 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Level init: clears the latches and music state, flag 12 = 1, TIE laser turn rate 7.5;
 *        registers 3 dialogue conditions.
 * @details Returns 0.
 */
int __cdecl game_Level11_Initialize_4E2F30(void);
/**
 * @brief Level restart hook: no action.
 * @details Returns 0.
 */
int __cdecl game_Level11_Restart_4E3067(void);
/**
 * @brief Fest per-frame hook.
 * @param dt Frame delta, forwarded to the music helper.
 * @return 0.
 */
int __cdecl game_Level11_Tick_4E306E(float dt);
/**
 * @brief Finalize: SetFriendlySaves(7 - (counter86 + counter88)).
 * @details Returns 0.
 */
int __cdecl game_Level11_Finalize_4E36E0(void);

/* ------------------------------------------------------------------ */
/*  Dialogue.                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback: cues 173 ("Fighters at two-seven!") + 282.
 */
void __cdecl game_Level11_CueFightersA_4E3718(void);
/**
 * @brief Condition callback: cues 504 ("Watch for enemy fighters") + 283.
 */
void __cdecl game_Level11_CueWatchFighters_4E373B(void);
/**
 * @brief Condition callback: cue 754 (seeker-torpedo pickup line, delay 2.0).
 */
void __cdecl game_Level11_CueProtonUpgrade_4E375E(void);

/* ------------------------------------------------------------------ */
/*  Escort-music helper.                                               */
/* ------------------------------------------------------------------ */

/**
 * @brief Fest music helper: drives EscortMusicMode (current music field of MUSICRNG_LevelSettings)
 *        toward EscortMusicTarget.
 * @param dt Frame delta in seconds.
 * @details 1. Once (MusicStartLatch): flag1 && (!flag100 || flag125) -> Target = 0. 2.
 *          EscortMusicRequest == 1 -> request = 2, Target = 1. In 1 and 2 the music is switched to
 *          Target unless Mode == 2. 3. If !flag124 && flag125: flag111 -> Mode = 2 (switch once) and
 *          Timer = 6.0; else while Mode == 2, Timer -= dt and at Timer <= 0 (or NaN) Mode = Target.
 *          Otherwise Mode == 2 falls back to Target at once. Each switch calls
 *          mission_TriggerMusicEnter_40BB80("MUSICRNG_LevelSettings", Mode).
 */
void __cdecl game_Level11_UpdateEscortMusic_4E3775(float dt);

#ifdef __cplusplus
}
#endif
