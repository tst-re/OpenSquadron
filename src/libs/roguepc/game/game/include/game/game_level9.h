#pragma once

/**
 * @file game_level9.h
 * @brief Level 9 (Prisons of Kessel) mission script.
 *
 * Lifecycle hooks addressed by row 9 of the level table
 * (aiSys_LevelFunctions_5E8738) plus the condition and timer callbacks
 * registered by the Initialize hook and the prison loading chains.
 *
 * Original source: the Level9 object file of the game module (its source file name is not known).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 9 (Prisons of Kessel) Initialize hook: clears 5 globals, TIE laser turn rate 7.5,
 *        registers 17 conditions.
 */
int __cdecl game_Level9_Initialize_4E21E0(void);
/**
 * @brief Level 9 Restart hook: no per-restart state.
 */
int __cdecl game_Level9_Restart_4E2397(void);
/**
 * @brief Level 9 Finalize hook: LostCount = counter 37 + counter 38; friendly saves = 38 - LostCount.
 */
int __cdecl game_Level9_Finalize_4E239E(void);
/**
 * @brief Level 9 Tick hook (dt unused).
 * @param dt frame delta (ignored).
 * @return 0.
 * @details !FailLatch and counter 5 >= 1 -> FailLatch = 1, SignalMissionFailed, cue 356. flag 13 >= 1
 *          -> SignalMissionComplete, secondary bit 1 (every frame, no latch). Evac shuttle health
 *          (GetBoxAiHealthPercent "Evac_Shuttle"): < 35.0 or NaN -> cue 11 (ShuttleHp35Latch); < 15.0
 *          or NaN -> cue 26 (ShuttleHp15Latch); < 2.0 or NaN -> cue 28 (ShuttleHp2Latch).
 */
int __cdecl game_Level9_Tick_4E23D9(float dt);

/* ------------------------------------------------------------------ */
/*  Level-start / shield-generator / rescue-commence sequence.         */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 9 condition callback (counter 1 >= 1): cue 270; flags 15, 24..31 and 33 = 1.
 */
void __cdecl game_Level9_OnLevelStart_4E24DF(void);
/**
 * @brief Level 9 condition callback (counter 2 >= 1): cues 621 (1.5 s) and 18 (0).
 */
void __cdecl game_Level9_CueRebelsLocated_4E256B(void);
/**
 * @brief Level 9 condition callback (counter 3 >= 1): timer 1.0 s -> ShieldGenDialogue.
 */
void __cdecl game_Level9_ArmShieldGenSeq_4E258E(void);
/**
 * @brief Level 9 timer callback: if flag 2 == 0 and flag 6 == 1 -> cues 19 (0.5 s), 594 (0), timer 5.0
 *        s -> OnShieldGenDown, flag 33 = 0, SetClearPrimaryFlagBit(0, 2).
 */
void __cdecl game_Level9_ShieldGenDialogue_4E25A5(void);
/**
 * @brief Level 9 timer callback (5 s after ShieldGenDialogue): flag 32 = 1, camera "Camera_Gen", flag
 *        14 = 1.
 */
void __cdecl game_Level9_OnShieldGenDown_4E260F(void);
/**
 * @brief Level 9 condition callback (counter 4 >= 1): timer 4.0 s -> OnRescueCommence.
 */
void __cdecl game_Level9_ArmRescueCommence_4E2639(void);
/**
 * @brief Level 9 timer callback: if flag 2 == 1 and flag 6 == 1 -> cue 20, counter 6 += 1, secondary
 *        bit 2, flag 33 = 0.
 */
void __cdecl game_Level9_OnRescueCommence_4E2650(void);

/* ------------------------------------------------------------------ */
/*  Prison-complete / all-prisons-complete cues.                       */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 9 condition callback (flag 7 == 1): cues 22, 747 (2.0 s), flag 121 = 1,
 *        QueueEventSong(5).
 */
void __cdecl game_Level9_OnPrison1Complete_4E26A1(void);
/**
 * @brief Level 9 condition callback (flag 8 == 1): cues 22, 747 (2.0 s), flag 122 = 1,
 *        QueueEventSong(5).
 */
void __cdecl game_Level9_OnPrison2Complete_4E26DA(void);
/**
 * @brief Level 9 condition callback (flag 9 == 1): cue 22, flag 123 = 1, QueueEventSong(5).
 */
void __cdecl game_Level9_OnPrison3Complete_4E2713(void);
/**
 * @brief Level 9 condition callback (flag 10 == 1): cue 23 "Last group scanned".
 */
void __cdecl game_Level9_CueLastGroupScanned_4E273A(void);
/**
 * @brief Level 9 condition callback (flag 11 == 1): cue 24, flag 124 = 1, QueueEventSong(7).
 */
void __cdecl game_Level9_OnAllPrisonsComplete_4E274B(void);
/**
 * @brief Level 9 condition callback (counter 7 >= 3): cue 7 "I'm clear" unless FailLatch is set.
 */
void __cdecl game_Level9_CueClear_4E2772(void);
/**
 * @brief Level 9 condition callback (counter 8 >= 1): cues 11 (0) and 27 (1.0 s).
 */
void __cdecl game_Level9_CueShuttleUnderAttack_4E278C(void);

/* ------------------------------------------------------------------ */
/*  Prison A loading state machine (arm -> step1..4 -> done).          */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 9 condition callback (counter 7 >= 3): starts prison A chain, timer 1.0 s -> Step1.
 */
void __cdecl game_Level9_PrisonALoadArm_4E27AC(void);
/**
 * @brief Level 9 prison A chain step 1 (timer callback): counter 16 += 1, timer 1.0 s ->
 *        game_Level9_PrisonALoadStep2_4E27E6.
 */
void __cdecl game_Level9_PrisonALoadStep1_4E27C3(void);
/**
 * @brief Level 9 prison A chain step 2 (timer callback): counter 19 += 1, timer 13.0 s ->
 *        game_Level9_PrisonALoadStep3_4E2809.
 */
void __cdecl game_Level9_PrisonALoadStep2_4E27E6(void);
/**
 * @brief Level 9 prison A chain step 3 (timer callback): counter 17 += 1, timer 1.0 s ->
 *        game_Level9_PrisonALoadStep4_4E282C.
 */
void __cdecl game_Level9_PrisonALoadStep3_4E2809(void);
/**
 * @brief Level 9 prison A chain step 4 (timer callback): counter 18 += 1, timer 15.0 s ->
 *        game_Level9_PrisonALoadDone_4E284F.
 */
void __cdecl game_Level9_PrisonALoadStep4_4E282C(void);
/**
 * @brief Level 9 prison A chain end (timer callback): flag 20 = 1.
 */
void __cdecl game_Level9_PrisonALoadDone_4E284F(void);

/* ------------------------------------------------------------------ */
/*  Prison B loading state machine (arm -> step1..4 -> done).          */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 9 condition callback (counter 32 >= 1): starts prison B chain, timer 1.0 s -> Step1, cue
 *        628.
 */
void __cdecl game_Level9_PrisonBLoadArm_4E2860(void);
/**
 * @brief Level 9 prison B chain step 1 (timer callback): counter 20 += 1, timer 1.0 s ->
 *        game_Level9_PrisonBLoadStep2_4E28A9.
 */
void __cdecl game_Level9_PrisonBLoadStep1_4E2886(void);
/**
 * @brief Level 9 prison B chain step 2 (timer callback): counter 23 += 1, timer 15.0 s ->
 *        game_Level9_PrisonBLoadStep3_4E28CC.
 */
void __cdecl game_Level9_PrisonBLoadStep2_4E28A9(void);
/**
 * @brief Level 9 prison B chain step 3 (timer callback): counter 21 += 1, timer 1.0 s ->
 *        game_Level9_PrisonBLoadStep4_4E28EF.
 */
void __cdecl game_Level9_PrisonBLoadStep3_4E28CC(void);
/**
 * @brief Level 9 prison B chain step 4 (timer callback): counter 22 += 1, timer 22.0 s ->
 *        game_Level9_PrisonBLoadDone_4E2912.
 */
void __cdecl game_Level9_PrisonBLoadStep4_4E28EF(void);
/**
 * @brief Level 9 prison B chain end (timer callback): flag 21 = 1.
 */
void __cdecl game_Level9_PrisonBLoadDone_4E2912(void);

/* ------------------------------------------------------------------ */
/*  Prison C loading state machine (arm -> step1..4 -> done).          */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 9 condition callback (counter 11 >= 3): starts prison C chain, timer 1.0 s -> Step1, cue
 *        7.
 */
void __cdecl game_Level9_PrisonCLoadArm_4E2923(void);
/**
 * @brief Level 9 prison C chain step 1 (timer callback): counter 24 += 1, timer 1.0 s ->
 *        game_Level9_PrisonCLoadStep2_4E2969.
 */
void __cdecl game_Level9_PrisonCLoadStep1_4E2946(void);
/**
 * @brief Level 9 prison C chain step 2 (timer callback): counter 27 += 1, timer 15.0 s ->
 *        game_Level9_PrisonCLoadStep3_4E298C.
 */
void __cdecl game_Level9_PrisonCLoadStep2_4E2969(void);
/**
 * @brief Level 9 prison C chain step 3 (timer callback): counter 25 += 1, timer 1.0 s ->
 *        game_Level9_PrisonCLoadStep4_4E29AF.
 */
void __cdecl game_Level9_PrisonCLoadStep3_4E298C(void);
/**
 * @brief Level 9 prison C chain step 4 (timer callback): counter 26 += 1, timer 19.0 s ->
 *        game_Level9_PrisonCLoadDone_4E29D2.
 */
void __cdecl game_Level9_PrisonCLoadStep4_4E29AF(void);
/**
 * @brief Level 9 prison C chain end (timer callback): flag 22 = 1.
 */
void __cdecl game_Level9_PrisonCLoadDone_4E29D2(void);

/* ------------------------------------------------------------------ */
/*  Prison D loading state machine (arm -> step1..4 -> done).          */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 9 condition callback (counter 14 >= 3): starts prison D chain, timer 1.0 s -> Step1, cue
 *        7.
 */
void __cdecl game_Level9_PrisonDLoadArm_4E29E3(void);
/**
 * @brief Level 9 prison D chain step 1 (timer callback): counter 28 += 1, timer 1.0 s ->
 *        game_Level9_PrisonDLoadStep2_4E2A29.
 */
void __cdecl game_Level9_PrisonDLoadStep1_4E2A06(void);
/**
 * @brief Level 9 prison D chain step 2 (timer callback): counter 31 += 1, timer 30.0 s ->
 *        game_Level9_PrisonDLoadStep3_4E2A4C.
 */
void __cdecl game_Level9_PrisonDLoadStep2_4E2A29(void);
/**
 * @brief Level 9 prison D chain step 3 (timer callback): counter 29 += 1, timer 1.0 s ->
 *        game_Level9_PrisonDLoadStep4_4E2A6F.
 */
void __cdecl game_Level9_PrisonDLoadStep3_4E2A4C(void);
/**
 * @brief Level 9 prison D chain step 4 (timer callback): counter 30 += 1, timer 38.0 s ->
 *        game_Level9_PrisonDLoadDone_4E2A92.
 */
void __cdecl game_Level9_PrisonDLoadStep4_4E2A6F(void);
/**
 * @brief Level 9 prison D chain end (timer callback): flag 23 = 1.
 */
void __cdecl game_Level9_PrisonDLoadDone_4E2A92(void);

/* ------------------------------------------------------------------ */
/*  Bonus cue / misc flag.                                             */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 9 condition callback (flag 35 == 1): cue 665 (seeker missile upgrade).
 */
void __cdecl game_Level9_CueSeekerUpgrade_4E2AA3(void);
/**
 * @brief Level 9 condition callback (flag 2 == 1): flag 120 = 1.
 */
void __cdecl game_Level9_SetFlag120_4E2AB7(void);

#ifdef __cplusplus
}
#endif
