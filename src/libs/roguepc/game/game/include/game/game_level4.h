#pragma once

/**
 * @file game_level4.h
 * @brief Level 4 (Gerrard V) mission script.
 *
 * Lifecycle hooks addressed by row 4 of the level table
 * (aiSys_LevelFunctions_5E8738) plus the condition and timer callbacks
 * registered by the Initialize hook and the Tick phase machine.
 *
 * Original source: the Level4 object file of the game module (its source file name is not known).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 4 (Gerrard V) Initialize hook.
 */
int __cdecl game_Level4_Initialize_4E0B10(void);
/**
 * @brief Level 4 Restart hook: does nothing.
 */
int __cdecl game_Level4_Restart_4E0C5D(void);
/**
 * @brief Level 4 Finalize hook: mission_SetFriendlySaves_40B4FC(6 - (counter 40 + counter 15)).
 */
int __cdecl game_Level4_Finalize_4E0C64(void);
/**
 * @brief Level 4 (Gerrard V) per-step hook.
 * @param dt Step time (not read).
 * @return Always 0.
 */
int __cdecl game_Level4_Tick_4E0C9C(float dt);

/* ------------------------------------------------------------------ */
/*  Dialogue cues.                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief One-shot condition callback (flag 10 == 1): cue 10 (mission_PlaySpeechCue_40BB46).
 */
void __cdecl game_Level4_CueOneDown_4E0ED1(void);
/**
 * @brief One-shot condition callback (counter 15 >= 1): cue 11 (1 s); with counter 30 < 3 also cue 673
 *        (0 s).
 */
void __cdecl game_Level4_CueWheresCover_4E0EE0(void);
/**
 * @brief One-shot condition callback (counter 15 >= 2): cue 51 (0.5 s); with counter 30 < 3 also cue
 *        673 (0 s).
 */
void __cdecl game_Level4_CueNeedYWings_4E0F23(void);
/**
 * @brief One-shot condition callback (counter 15 >= 3): cue 52 (1 s).
 */
void __cdecl game_Level4_CueGoldSquadronLost_4E0F66(void);
/**
 * @brief One-shot condition callback (counter 29 >= 2): cue 40 (0.75 s).
 */
void __cdecl game_Level4_CueGoodWork_4E0F7A(void);
/**
 * @brief One-shot condition callback (flag 30 == 1): cue 39 (1 s).
 */
void __cdecl game_Level4_CueNiceShot_4E0F8E(void);

/* ------------------------------------------------------------------ */
/*  Wedge/128th cutscene.                                               */
/* ------------------------------------------------------------------ */

/**
 * @brief One-shot condition callback (flag 12 == 1): camera Cut_Camera, cues 568, 48, 322 (0 s), timers
 *        2 s -> SwitchYWingPaths and 7 s -> KillCutsceneTies, event song 3, flag 111 = 1.
 */
void __cdecl game_Level4_WedgeCutscene_4E0FA2(void);
/**
 * @brief Timer callback: switches boxes Y_Wing_uno, Y_Wing_dos and Y_Wing_tres to spline box
 *        y_wing_intercity (mission_SwitchBoxSplinePath_40B78A).
 */
void __cdecl game_Level4_SwitchYWingPaths_4E1018(void);
/**
 * @brief Timer callback: DamageBox(cut_tie_int1, 2) and DamageBox(cut_tie_int2, 2).
 */
void __cdecl game_Level4_KillCutsceneTies_4E1053(void);

/* ------------------------------------------------------------------ */
/*  Yachts clear / bonus cues / counter-31 phase machine.               */
/* ------------------------------------------------------------------ */

/**
 * @brief One-shot condition callback (flag 3 == 1): game_Level4_YachtsClear_653AA8 = 1, cue 39 (2 s),
 *        secondary bit 3.
 */
void __cdecl game_Level4_OnYachtsClear_4E1076(void);
/**
 * @brief One-shot condition callback (flag 4 == 1): cue 50 (2 s).
 */
void __cdecl game_Level4_CueBombsUpgrade_4E109E(void);
/**
 * @brief One-shot condition callback (flag 2 == 1): cue 254 (1 s).
 */
void __cdecl game_Level4_CueAccelerate_4E10B2(void);
/**
 * @brief Timer callback (5 s, from game_Level4_Tick_4E0C9C): game_Level4_Phase2Armed_653AA4 = 1.
 */
void __cdecl game_Level4_ArmPhase2_4E10C9(void);
/**
 * @brief Timer callback (7 s after Initialize): game_Level4_Phase1Armed_653A98 = 1.
 */
void __cdecl game_Level4_ArmPhase1_4E10D8(void);
/**
 * @brief Timer callback (counter 31 == 2 phase): DamageBox(Y_Wing_uno, 211).
 */
void __cdecl game_Level4_DamageYWingUno_4E10E7(void);
/**
 * @brief Timer callback (counter 31 == 3 phase): DamageBox(Y_Wing_dos, 211).
 */
void __cdecl game_Level4_DamageYWingDos_4E10FE(void);
/**
 * @brief Timer callback (counter 31 == 5 phase): DamageBox(Y_Wing_tres, 211).
 */
void __cdecl game_Level4_DamageYWingTres_4E1115(void);

#ifdef __cplusplus
}
#endif
