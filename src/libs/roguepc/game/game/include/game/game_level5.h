#pragma once

/**
 * @file game_level5.h
 * @brief Level 5 (Jade Moon) mission script.
 *
 * Lifecycle hooks addressed by row 5 of the level table
 * (aiSys_LevelFunctions_5E8738) plus the condition and timer callbacks registered
 * by the Initialize hook.
 *
 * Original source: the Level5 object file of the game module (its source file name is not known).
 */

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ */
/*  Lifecycle (level-script dispatch table shape).                     */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 5 (Jade Moon) Initialize hook: clears both latches and registers 10 conditions.
 */
int __cdecl game_Level5_Initialize_4E1130(void);
/**
 * @brief Level 5 Restart hook: no per-restart state.
 */
int __cdecl game_Level5_Restart_4E121D(void);
/**
 * @brief Level 5 Finalize hook: friendly saves = 7 - (counter 40 + counter 2).
 */
int __cdecl game_Level5_Finalize_4E1224(void);
/**
 * @brief Level 5 Tick hook (dt unused).
 * @param dt frame delta (ignored).
 * @return 0.
 * @details counter 2 >= 4 and !FailLatch -> FailLatch = 1, SignalMissionFailed, cues 17 (1.0 s), 221
 *          (1.0 s), 331 (0.5 s). counter 4 >= 9 and !CompleteLatch -> CompleteLatch = 1,
 *          SignalMissionComplete, secondary bits 1 and 3.
 */
int __cdecl game_Level5_Tick_4E125C(float dt);

/* ------------------------------------------------------------------ */
/*  Shield-generator takedown cutscene.                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 5 condition callback (flag 35 == 1): shield generator destroyed.
 */
void __cdecl game_Level5_OnShieldGeneratorDown_4E12F8(void);
/**
 * @brief Level 5 timer callback (10 s after OnShieldGeneratorDown): byte reg 0 = 1.
 */
void __cdecl game_Level5_OnCutsceneEnd_4E1515(void);

/* ------------------------------------------------------------------ */
/*  Dialogue cues.                                                      */
/* ------------------------------------------------------------------ */

/**
 * @brief Level 5 condition callback (counter 2 >= 1): immediate cue 11 "Where's our cover".
 */
void __cdecl game_Level5_CueWheresCoverA_4E13E1(void);
/**
 * @brief Level 5 condition callback (counter 2 >= 2): cue 11 "Where's our cover" after 1.0 s.
 */
void __cdecl game_Level5_CueWheresCoverB_4E13F0(void);
/**
 * @brief Level 5 condition callback (counter 2 >= 3): cue 349 "This isn't gonna work" after 1.0 s.
 */
void __cdecl game_Level5_CueNotWorking_4E1404(void);
/**
 * @brief Level 5 condition callback (flag 32 == 1): cue 175 "Good shooting" after 1.0 s.
 */
void __cdecl game_Level5_CueGoodShooting_4E141B(void);
/**
 * @brief Level 5 condition callback (flag 4 == 1): if flag 40 == 1 and flag 35 == 0, cues 219, 571, 326
 *        (no delay).
 */
void __cdecl game_Level5_CueShieldGeneratorTarget_4E1432(void);
/**
 * @brief Level 5 condition callback (flag 2 == 1): private-channel dialogue cues 569 (0), 324 (1.0 s),
 *        570 (0), 325 (0).
 */
void __cdecl game_Level5_CueKasanTrapDialogue_4E1481(void);
/**
 * @brief Level 5 condition callback (flag 40 == 1): if flag 35 == 0, cue 13 "We can't get past the base
 *        shield" after 1.0 s.
 */
void __cdecl game_Level5_CueShieldBlocking_4E14C5(void);
/**
 * @brief Level 5 condition callback (flag 31 == 1): cue 355 (advanced shield upgrade) after 1.0 s.
 */
void __cdecl game_Level5_CueShieldUpgrade_4E14E7(void);
/**
 * @brief Level 5 condition callback (flag 51 == 1): cue 676 "Stay low to avoid that missile fire" after
 *        1.0 s.
 */
void __cdecl game_Level5_CueStayLow_4E14FE(void);

#ifdef __cplusplus
}
#endif
