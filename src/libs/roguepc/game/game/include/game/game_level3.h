#pragma once

/**
 * @file game_level3.h
 * @brief Level 3 (Corellia) mission script.
 *
 * Lifecycle hooks addressed by row 3 of the level table
 * (aiSys_LevelFunctions_5E8738) plus the condition and timer callbacks
 * registered by the Initialize hook.
 *
 * Original source: the Level3 object file of the game module (its source file name is not known).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 3 (Corellia) Initialize hook.
 */
int __cdecl game_Level3_Initialize_4E0270(void);
/**
 * @brief Level 3 Restart hook: does nothing.
 */
int __cdecl game_Level3_Restart_4E042D(void);
/**
 * @brief Level 3 Finalize hook: game_Level3_LossTotal_653A90 = counter 27 + counter 28, then
 *        mission_SetFriendlySaves_40B4FC(100 - total).
 */
int __cdecl game_Level3_Finalize_4E0434(void);
/**
 * @brief Level 3 (Corellia) per-step hook.
 * @param dt Step time (not read).
 * @return Always 0.
 * @details Flag tests are signed '>= 1' (cmp 1; jl). The first three failures share
 *          game_Level3_FailLatch_653A8C: - flag 4 >= 1 -> latch, mission failed, DamageBox 99999 on
 *          Han_Solo_Stationary and Rieekan_Shuttle_Stationary, cues 320 (0 s), 331 (0.5 s); - flag 18
 *          >= 1 -> latch, failed, cues 567, 6 (0 s), 93 (0.5 s); - counter 22 >= 1 -> secondary bits 2,
 *          3, 4, mission complete, cue 7 (no latch: repeats every step while the counter holds); - flag
 *          21 >= 1 -> latch, failed, cues 86 (0 s), 93 (0.5 s).
 */
int __cdecl game_Level3_Tick_4E046F(float dt);

/* ------------------------------------------------------------------ */
/*  Government-building cutscene.                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief One-shot condition callback (counter 29 >= 6): 3 s timer ->
 *        game_Level3_OnGvtBuildingHit_4E05CA.
 */
void __cdecl game_Level3_ArmGvtBuildingCutscene_4E05B3(void);
/**
 * @brief Timer callback: AddCounter(1, 6), flags 6 and 39 = 1, camera Camera_Gvt_Bldg, cues 90 (0.5 s),
 *        565 (0 s), AddCounter(13, 1), 2 s timer -> game_Level3_ClearCutsceneFlag6_4E065E, secondary
 *        bit 1, clear primary bit 2, flag 110 = 1.
 */
void __cdecl game_Level3_OnGvtBuildingHit_4E05CA(void);
/**
 * @brief Timer callback: flag 6 = 0.
 */
void __cdecl game_Level3_ClearCutsceneFlag6_4E065E(void);

/* ------------------------------------------------------------------ */
/*  Madine contact / rescue sequence.                                  */
/* ------------------------------------------------------------------ */

/**
 * @brief One-shot condition callback (counter 3 >= 1): cue 257 (0 s), 6 s timer ->
 *        game_Level3_MadineContactDialogue_4E06A1, flag 33 = 1.
 */
void __cdecl game_Level3_OnFormUp_4E066F(void);
/**
 * @brief Timer callback: clear primary bit 1, cues 653 (0 s), 282 (0.2 s, 0x3E4CCCCD), 259, 495 (0 s),
 *        AddCounter(12, 1).
 */
void __cdecl game_Level3_MadineContactDialogue_4E06A1(void);
/**
 * @brief One-shot condition callback (counter 10 >= 1): cue 563 (0 s).
 */
void __cdecl game_Level3_CueTechCenter_4E0720(void);
/**
 * @brief One-shot condition callback (counter 5 >= 1): cue 316 (0 s), cue 91 (2.5 s).
 */
void __cdecl game_Level3_CueCityUnderAttack_4E0734(void);
/**
 * @brief One-shot condition callback (counter 4 >= 1): cues 629 and 564 (0 s).
 */
void __cdecl game_Level3_CueProbeDroids_4E06FD(void);
/**
 * @brief One-shot condition callback (counter 19 >= 8): 3 s timer ->
 *        game_Level3_MadineRescueDialogue_4E076E.
 */
void __cdecl game_Level3_ArmMadineRescue_4E0757(void);
/**
 * @brief Timer callback: 5 s timer -> game_Level3_MadineCutscene_4E07BE, cues 4 and 566 (0.5 s), clear
 *        primary bit 3, flag 40 = 1.
 */
void __cdecl game_Level3_MadineRescueDialogue_4E076E(void);
/**
 * @brief Timer callback: camera Camera_CM_1, AddCounter(15, 1), flag 8 = 1, 8 s timer ->
 *        game_Level3_MadineCutsceneEnd_4E081C, flag 110 = 0, flag 111 = 1, event song 3.
 */
void __cdecl game_Level3_MadineCutscene_4E07BE(void);
/**
 * @brief Timer callback: flag 9 = 1, flag 8 = 0.
 */
void __cdecl game_Level3_MadineCutsceneEnd_4E081C(void);

/* ------------------------------------------------------------------ */
/*  Han/Chewie arrival cutscene.                                       */
/* ------------------------------------------------------------------ */

/**
 * @brief One-shot condition callback (counter 14 >= 4): cue 92 (0 s), AddCounter(17, 1), 5 s timer ->
 *        game_Level3_HanChewieArrivalCutscene_4E0868.
 */
void __cdecl game_Level3_ArmHanArrival_4E0839(void);
/**
 * @brief Timer callback: flags 11, 12 = 1, camera Camera_Solo_New, cues 488, 486, 342 (0 s), 141 (1 s),
 *        1, 317, 142 (0 s); timers 15 s -> SetFlag16, 16 s -> SetFlag31, 20 s -> CueWalkerAtTower; flag
 *        111 = 0; 6 s timer -> QueueArrivalSong.
 */
void __cdecl game_Level3_HanChewieArrivalCutscene_4E0868(void);
/**
 * @brief Timer callback: event song 5.
 */
void __cdecl game_Level3_QueueArrivalSong_4E094F(void);
/**
 * @brief Timer callback: flag 31 = 1.
 */
void __cdecl game_Level3_SetFlag31_4E095E(void);
/**
 * @brief Timer callback: flag 16 = 1.
 */
void __cdecl game_Level3_SetFlag16_4E096F(void);

/* ------------------------------------------------------------------ */
/*  Capital Tower evacuation / start shuttle.                          */
/* ------------------------------------------------------------------ */

/**
 * @brief One-shot condition callback (flag 17 == 1): cues 3, 2, 143 (0 s), AddCounter(20, 1).
 */
void __cdecl game_Level3_CueEvacuateTower_4E0980(void);
/**
 * @brief One-shot condition callback (counter 18 >= 2): flag 17 = 1.
 */
void __cdecl game_Level3_SetFlag17_4E09B8(void);
/**
 * @brief One-shot condition callback (counter 25 >= 2): 3 s timer -> game_Level3_OnStartShuttle_4E09E0.
 */
void __cdecl game_Level3_ArmStartShuttle_4E09C9(void);
/**
 * @brief Timer callback: flags 19, 20 = 1, AddCounter(23, 1), camera Camera_HL_Shuttle, cue 5 (0 s),
 *        AddCounter(6, 1), flag 111 = 1.
 */
void __cdecl game_Level3_OnStartShuttle_4E09E0(void);
/**
 * @brief One-shot condition callback (counter 21 >= 2): AddCounter(24, 1), cue 670 (0 s), clear primary
 *        bit 4.
 */
void __cdecl game_Level3_OnMadineEvacDispatch_4E0A3A(void);

/* ------------------------------------------------------------------ */
/*  Bonus cues / objectives / misc flag.                               */
/* ------------------------------------------------------------------ */

/**
 * @brief One-shot condition callback (flag 26 == 1): cue 755 (2 s).
 */
void __cdecl game_Level3_CueProtonUpgrade_4E0A66(void);
/**
 * @brief Timer callback: cue 671 (0 s).
 */
void __cdecl game_Level3_CueWalkerAtTower_4E0A7D(void);
/**
 * @brief One-shot condition callback (flag 28 == 1): cues 294 and 295 (0 s).
 */
void __cdecl game_Level3_CueUseTowCables_4E0A91(void);
/**
 * @brief One-shot condition callback (flag 36 == 1): DamageBox(GVT_BLDG_main, 15000).
 */
void __cdecl game_Level3_DestroyGvtBuilding_4E0AB4(void);
/**
 * @brief One-shot condition callback (flag 37 == 1): DamageBox(Tech_Center_Main, 13000).
 */
void __cdecl game_Level3_DestroyTechCenter_4E0ACB(void);
/**
 * @brief One-shot condition callback (flag 38 == 1): DamageBox(GVT_BLDG_main, 15000) (literal at
 *        0x609368).
 */
void __cdecl game_Level3_DestroyGvtBuilding2_4E0AE2(void);
/**
 * @brief One-shot condition callback (counter 111 >= 3): flag 111 = 0.
 */
void __cdecl game_Level3_ClearFlag111_4E0AF9(void);

#ifdef __cplusplus
}
#endif
