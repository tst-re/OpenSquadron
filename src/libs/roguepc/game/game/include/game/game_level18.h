#pragma once

/**
 * @file game_level18.h
 * @brief Level 18 (Hoth) mission script.
 *
 * Registers the Hoth mission-event graph: generator-defence fail paths
 * (REB_GENERATOR health / system flag), the AT-AT tow-cable cutscene
 * (with wingmen spline path switch) and the Rogue-Ten-down cutscene.
 * Lifecycle entry points
 * (Initialize/Restart/Finalize/Tick) follow the same shape as every other
 * @c game_LevelN_* mission script and are addressed by the level-script
 * dispatch table (aiSys_LevelFunctions_5E8738, owned by the aiSys module).
 *
 * Original source file: the level-18 script object file (its own translation
 * unit; the source file name is not recorded in the binary).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Level init: reset the four state latches, register five one-shot conditions (cnt2>=3, cnt3>=4,
 *        cnt3>=6, flag6==1, cnt4>=4) and no timers, play the opening cue 700.
 * @details Returns 0.
 */
int __cdecl game_Level18_Initialize_4E5870(void);
/**
 * @brief Level restart hook: empty body.
 * @details Returns 0.
 */
int __cdecl game_Level18_Restart_4E5917(void);
/**
 * @brief Level finalize hook: empty body (0x4E591E reads no counter).
 * @details Returns 0.
 */
int __cdecl game_Level18_Finalize_4E591E(void);
/**
 * @brief Hoth per-frame hook.
 * @param dt Frame delta (unused).
 * @return 0.
 * @details - life("reb_generator") < 65 and State0 == 0: mission failed, State0 = 1,
 *          CAMERA_FAIL_6098EC, cues 17 and 6 (0.0 s), 5.0 s timer -> DamageGeneratorA. - flag 7 == 1
 *          and State0 == 0: same with CAMERA_FAIL_6098F8 and DamageGeneratorB. - cnt4 == 8 and State3
 *          == 0: mission complete, CAMERA_WIN_CUT_1_609904, cues 702 (0.0) and 703 (1.0), secondary
 *          flag bit 3, QueueEventSong(7), State3 = 1.
 */
int __cdecl game_Level18_Tick_4E5925(float dt);

/* ------------------------------------------------------------------ */
/*  AT-AT tow-cable cutscene.                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback: registers the 3.0 s OnAtatCutscene timer.
 */
void __cdecl game_Level18_ArmAtatCutscene_4E5A54(void);
/**
 * @brief Timer callback: camera CAMERA_ON_ATAT + tow-cable cues (294/295/311) + wingmen spline switch +
 *        music.
 */
void __cdecl game_Level18_OnAtatCutscene_4E5A6B(void);

/* ------------------------------------------------------------------ */
/*  Rogue-Ten-down cutscene.                                           */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback: registers the 5.0 s OnRogueCutscene timer + music field 1.
 */
void __cdecl game_Level18_ArmRogueCutscene_4E5B1B(void);
/**
 * @brief Timer callback: camera CAMERA_ON_ROGUE + cue 701 ("Rogue Ten is down") + 282/283.
 */
void __cdecl game_Level18_OnRogueCutscene_4E5B4F(void);

/* ------------------------------------------------------------------ */
/*  Dialogue cues.                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback: "Good shooting / Thanks" (540/318).
 */
void __cdecl game_Level18_CueGoodShooting_4E5BA5(void);
/**
 * @brief Condition callback: "Another victory / Don't get cocky" (560/314).
 */
void __cdecl game_Level18_CueDontGetCocky_4E5BCB(void);
/**
 * @brief Condition callback: "Rogue Ten needs our help!" (cue 550) once, if cnt3 == 6.
 */
void __cdecl game_Level18_CueRogueTenHelp_4E5BF1(void);

/* ------------------------------------------------------------------ */
/*  Generator-defence fail paths.                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Timer callback: DamageBox("reb_generator", 66) -- generator-fail path A.
 */
void __cdecl game_Level18_DamageGeneratorA_4E5C27(void);
/**
 * @brief Timer callback: DamageBox("reb_generator", 801) -- generator-fail path B.
 */
void __cdecl game_Level18_DamageGeneratorB_4E5C3B(void);

#ifdef __cplusplus
}
#endif
