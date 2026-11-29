#pragma once

/**
 * @file game_level2.h
 * @brief Level 2 (Nonnah) mission script.
 *
 * Lifecycle hooks addressed by row 2 of the level table
 * (aiSys_LevelFunctions_5E8738), the EnterLevelMusic helper and the
 * condition/timer callbacks registered by the Initialize hook.
 *
 * Original source: the Level2 object file of the game module (its source file name is not known).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Initialize hook: clears the search latches, flag 32, registers the dialogue and found-ship
 *        conditions, primary bit 3.
 * @details @return 0.
 */
int __cdecl game_Level2_Initialize_4DF6D0(void);
/**
 * @brief Restart hook: does nothing.
 * @details @return 0.
 */
int __cdecl game_Level2_Restart_4DF86A(void);
/**
 * @brief Finalize hook: SetFriendlySaves(1 - counter 40).
 * @details @return 0.
 */
int __cdecl game_Level2_Finalize_4DF871(void);
/**
 * @brief Level 2 (Nonnah) per-step hook.
 * @param dt Step time (not read).
 * @return Always 0.
 */
int __cdecl game_Level2_Tick_4DF899(float dt);

/* ------------------------------------------------------------------ */
/*  Level-entry / inbound-TIEs cue.                                    */
/* ------------------------------------------------------------------ */

/**
 * @brief Helper: clears flags 110..112 (NOP_609270 list) and enters MUSICRNG_LevelSettings.
 */
void __cdecl game_Level2_EnterLevelMusic_4DFFA4(void);
/**
 * @brief Condition callback (counter 61 >= 1): cue 164.
 */
void __cdecl game_Level2_CueTiesInbound_4DFFC7(void);

/* ------------------------------------------------------------------ */
/*  Protect-crew dialogue (3 search locations).                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback (flag 4 == 1): cue 313.
 */
void __cdecl game_Level2_CueProtectCrewA_4DFFDB(void);
/**
 * @brief Condition callback (flag 5 == 1): cue 313.
 */
void __cdecl game_Level2_CueProtectCrewB_4DFFEF(void);
/**
 * @brief Condition callback (flag 6 == 1): cue 313.
 */
void __cdecl game_Level2_CueProtectCrewC_4E0003(void);

/* ------------------------------------------------------------------ */
/*  Take-out-tanks dialogue (3 search locations).                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback (flag 64 == 1): cue 501.
 */
void __cdecl game_Level2_CueTakeOutTanksA_4E0017(void);
/**
 * @brief Condition callback (flag 65 == 1): cue 501.
 */
void __cdecl game_Level2_CueTakeOutTanksB_4E002B(void);
/**
 * @brief Condition callback (flag 66 == 1): cue 501.
 */
void __cdecl game_Level2_CueTakeOutTanksC_4E003F(void);

/* ------------------------------------------------------------------ */
/*  Keep-searching dialogue (3 search locations).                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback (flag 1 == 1): cues 312, 495, 269.
 */
void __cdecl game_Level2_CueKeepSearchingA_4E0053(void);
/**
 * @brief Condition callback (flag 2 == 1): cues 312, 495, 269.
 */
void __cdecl game_Level2_CueKeepSearchingB_4E0088(void);
/**
 * @brief Condition callback (flag 3 == 1): cues 312, 495, 269.
 */
void __cdecl game_Level2_CueKeepSearchingC_4E00BD(void);

/* ------------------------------------------------------------------ */
/*  Nonnah-under-attack dialogue (3 search locations).                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback (flag 61 == 1): cues 83, 37, flag 110 = 1.
 */
void __cdecl game_Level2_CueNonnahAttackedA_4E00F2(void);
/**
 * @brief Condition callback (flag 62 == 1): cues 83, 37, flag 111 = 1.
 */
void __cdecl game_Level2_CueNonnahAttackedB_4E0121(void);
/**
 * @brief Condition callback (flag 63 == 1): cues 83, 37, flag 112 = 1.
 */
void __cdecl game_Level2_CueNonnahAttackedC_4E014A(void);

/* ------------------------------------------------------------------ */
/*  Found-ship cutscene timers (3 search locations).                   */
/* ------------------------------------------------------------------ */

/**
 * @brief Condition callback (counter 11 >= 4): 1.5 s timer -> OnShipFoundA.
 */
void __cdecl game_Level2_ArmFoundShipTimerA_4E0173(void);
/**
 * @brief Timer callback: cues 285, 483, camera Camera_04, event song 3.
 */
void __cdecl game_Level2_OnShipFoundA_4E018A(void);
/**
 * @brief Condition callback (counter 12 >= 4): 1.5 s timer -> OnShipFoundB.
 */
void __cdecl game_Level2_ArmFoundShipTimerB_4E01C7(void);
/**
 * @brief Timer callback: cues 285, 483, camera Camera_05, event song 3.
 */
void __cdecl game_Level2_OnShipFoundB_4E01DE(void);
/**
 * @brief Condition callback (counter 13 >= 4): 1.5 s timer -> OnShipFoundC.
 */
void __cdecl game_Level2_ArmFoundShipTimerC_4E021B(void);
/**
 * @brief Timer callback: cues 285, 483, camera Camera_06, event song 3.
 */
void __cdecl game_Level2_OnShipFoundC_4E0232(void);

#ifdef __cplusplus
}
#endif
