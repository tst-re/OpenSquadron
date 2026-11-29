#pragma once

/**
 * @file mission.h
 * @brief Public API for mission.lib -- the mission/level-script runtime state
 *        subsystem for Star Wars: Rogue Squadron ("Scoundrel" engine).
 *
 * mission.lib owns the small banks of mission-script state (game-system flag
 * bank, counter bank, byte/float register banks, primary/secondary flag words,
 * per-frame mode flags, pause and fresh-entry gates, the friendly-saves tally)
 * plus the thin script-callable helpers per-level mission code (game_LevelN_*)
 * uses to read/write that state, poke L3DP level objects, register conditional
 * and timer gameplay events, drive cutscene cameras, and cue speech + music.
 *
 * Original: object file 0x40B280..0x40BBBB; the source file name is unknown (no assert strings).
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief No-argument callback stored in a gameEvents slot and run by
 *        gameEvents_Tick_469C51 when the slot fires.
 *
 * Original: gameEvents_Callback (GameEvents.c).
 */
#ifndef GAMEEVENTS_CALLBACK_DEFINED
#define GAMEEVENTS_CALLBACK_DEFINED
typedef void (__cdecl *gameEvents_Callback)(void);
#endif

/* ================================================================== */
/*  mission-owned globals used by other libraries                      */
/* ================================================================== */

/** @brief Homing turn rate copied into TIE primary-laser projectile commands
 *         (0x70406C). Reset to 0.5f by weapons_InitModule_4C632F, set per level
 *         through mission_SetTieLaserTurnRate_40BB39. */
extern float   mission_TieLaserTurnRate_70406C;

/** @brief Fresh-entry flag (0x704FEC): 1 when a level is entered from the
 *         frontend, 0 when it is restarted after a failure. Read by
 *         mission_IsRetryAttempt_40B4EB. */
extern uint8_t mission_FreshEntryFlag_704FEC;

/* ================================================================== */
/*  Level / craft / difficulty getters                                  */
/* ================================================================== */

/**
 * @brief Return the current level id.
 * @return game_levelId_704264 (0..19).
 */
int __cdecl mission_GetLevelId_40B280(void);

/**
 * @brief Return the active difficulty index.
 * @return game_DifficultyIndex_705508.
 */
int __cdecl mission_GetDifficultyIndex_40B28A(void);

/**
 * @brief Return the selected craft-model index of the player craft slot.
 * @return world_GetCraftSelectedCraftIdx_4D9D56(0).
 */
int __cdecl mission_GetSelectedCraftIdx_40B294(void);

/* ================================================================== */
/*  Flag / counter / register banks                                     */
/* ================================================================== */

/**
 * @brief Set a slot of the mission game-system flag bank.
 * @param flagIdx Slot index 1..128 (0 = no-op; no upper bound check).
 * @param value Flag value, stored as a byte.
 * @return Previous slot value zero-extended, or 1 when flagIdx == 0.
 */
int __cdecl mission_SetGameSystemFlag_40B2A3(int flagIdx, char value);

/**
 * @brief Set every slot named in a zero-terminated index list.
 * @param flagIdxList Zero-terminated array of slot indices (1..128).
 * @param value Flag value stored into each slot.
 */
void __cdecl mission_SetGameSystemFlagList_40B2D5(const uint8_t *flagIdxList, char value);

/**
 * @brief Read a slot of the mission game-system flag bank.
 * @param flagIdx Slot index 1..128; 0 is the always-true sentinel.
 * @return Slot value zero-extended, or 1 when flagIdx == 0.
 */
int __cdecl mission_GetGameSystemFlag_40B312(int flagIdx);

/**
 * @brief Store a counter and return the previous value.
 * @param counterIdx Slot index 1..128 (0 = no-op).
 * @param value New counter value.
 * @return Previous value (0 when counterIdx == 0).
 */
int __cdecl mission_SetCounterReturnPrev_40B331(int counterIdx, int value);

/**
 * @brief Add delta to a counter and return the new value.
 * @param counterIdx Slot index 1..128 (0 = no-op).
 * @param delta Signed increment.
 * @return New value (0 when counterIdx == 0).
 */
int __cdecl mission_AddCounter_40B360(int counterIdx, int delta);

/**
 * @brief Read a counter.
 * @param counterIdx Slot index 1..128; 0 reads as 0.
 * @return Counter value, or 0 when counterIdx == 0.
 */
int __cdecl mission_GetCounter_40B390(int counterIdx);

/**
 * @brief Store a byte register and return the previous value (no bounds check).
 * @param regIdx Slot index 0..5.
 * @param value New byte value.
 * @return Previous slot value (0..255).
 */
int __cdecl mission_SetByteRegReturnPrev_40B3A9(int regIdx, uint8_t value);

/**
 * @brief Set or clear one bit of the primary flag byte.
 * @param doSet Non-zero to set, zero to clear.
 * @param bit Bit ordinal 1..8 (mask 1 << (bit - 1)); others are ignored.
 */
void __cdecl mission_SetClearPrimaryFlagBit_40B3CE(int doSet, int bit);

/**
 * @brief Set one bit of the secondary flag byte (no clear path).
 * @param bit Bit ordinal 1..8 (mask 1 << (bit - 1)); others are ignored.
 */
void __cdecl mission_SetSecondaryFlagBit_40B426(int bit);

/**
 * @brief Read a float register (script timer).
 * @param regIdx Register index 0..7 (no bounds check).
 * @return Register value.
 */
float __cdecl mission_GetFloatReg_40B452(int regIdx);

/**
 * @brief Store a float register and return the previous value.
 * @param regIdx Register index 0..7 (no bounds check).
 * @param value New register value.
 * @return Previous register value.
 */
float __cdecl mission_SetFloatRegReturnPrev_40B461(int regIdx, float value);

/**
 * @brief Return the shared level/cutscene clock.
 * @return game_ElapsedSeconds_704268 in seconds.
 */
float __cdecl mission_GetElapsedSeconds_40B486(void);

/**
 * @brief Return the mission clock (not reset by cutscene playback).
 * @return game_MissionClockSeconds_704CDC in seconds.
 */
float __cdecl mission_GetMissionClockSeconds_40B491(void);

/**
 * @brief Return rand() % max truncated to 16 bits.
 * @param max Exclusive upper bound (must be non-zero).
 * @return rand() % max as a signed 16-bit value.
 */
int16_t __cdecl mission_RandRange_40B49C(int max);

/* ================================================================== */
/*  Mission end / retry / tally                                         */
/* ================================================================== */

/**
 * @brief Request the mission-failed end sequence.
 * @details Only while mission_PauseFlag_704D28 == 0: sets bit 0x04 of mission_ModeFlags_704D38 and
 *          flushes the speech queue.
 */
void __cdecl mission_SignalMissionFailed_40B4AD(void);

/**
 * @brief Request the mission-complete end sequence.
 * @details Only while mission_PauseFlag_704D28 == 0: sets bit 0x08 of mission_ModeFlags_704D38 and
 *          flushes the speech queue.
 */
void __cdecl mission_SignalMissionComplete_40B4CC(void);

/**
 * @brief Test whether the current level run is a retry after a failure.
 * @return Non-zero on a restarted attempt, 0 on a fresh entry.
 */
int __cdecl mission_IsRetryAttempt_40B4EB(void);

/**
 * @brief Store the run's friendly-survivor tally, clamped to 0..255.
 * @param survivors Signed tally; < 0 becomes 0, > 255 becomes 255.
 */
void __cdecl mission_SetFriendlySaves_40B4FC(int survivors);

/* ================================================================== */
/*  Event registration / cutscene camera                               */
/* ================================================================== */

/**
 * @brief Register a condition-triggered one-shot callback.
 * @param callback No-argument handler run by gameEvents_Tick_469C51.
 * @param flag Game-system flag index (0 = no flag test).
 * @param state Required flag value.
 * @param counter Mission counter index (0 = no counter test).
 * @param counterArg Threshold: fires when counter >= counterArg.
 * @return 1 if a slot was taken, 0 if all 48 slots are in use.
 */
int __cdecl mission_RegisterCondition_40B526(gameEvents_Callback callback, uint8_t flag, uint8_t state,
                                             uint8_t counter, int counterArg);

/**
 * @brief Register a one-shot timer callback.
 * @param callback No-argument handler run by gameEvents_Tick_469C51.
 * @param timerSeconds Delay in seconds.
 * @return 1 if a slot was taken, 0 if all 48 slots are in use.
 */
int __cdecl mission_RegisterTimer_40B557(gameEvents_Callback callback, float timerSeconds);

/**
 * @brief Request a cutscene view from a named L3D camera box.
 * @param cameraName Camera box name; the pointer is stored, so it must stay valid (callers pass string
 *       literals).
 */
void __cdecl mission_SetCutsceneCamera_40B57A(char *cameraName);

/* ================================================================== */
/*  Level-object (L3DP box) helpers                                     */
/* ================================================================== */

/**
 * @brief Distance between a named level object and the player craft.
 * @param boxName Level object (L3DP box) name.
 * @return Distance in world units (extended precision, not rounded to float); 10000000.0f when the box
 *         is missing or not spawned.
 */
double __cdecl mission_GetDistanceBoxToPlayer_40B596(char *boxName);

/**
 * @brief Y coordinate of craft slot 0 divided by 0.25f (= y * 4).
 * @return y / 0.25f, not rounded to float. The world is Y-down, so a more negative value means higher
 *         above the origin.
 */
double __cdecl mission_GetActiveCraftAltitude_40B64D(void);

/**
 * @brief Ask a named spawned object to change its spline speed (MSG_EVENT_COMMAND, tag 5).
 * @param boxName Level object (L3DP box) name.
 * @param speed New speed, or factor when isMultiplier == 1.
 * @param isMultiplier 1: speed is a factor on the current speed; other: absolute.
 * @param transitionTime Ramp time in seconds; <= 0 switches at once.
 */
void __cdecl mission_RequestBoxSpeedChange_40B665(char *boxName, float speed, char isMultiplier,
                                                  float transitionTime);

/**
 * @brief Put a named spawned AI object on a new spline path, full reset.
 * @param boxName Level object (L3DP box) name of the AI object.
 * @param splineBoxName Name of the spline record to follow.
 * @return The callee's result masked to 8 bits; 0 on any miss.
 */
int __cdecl mission_StartBoxSplinePath_40B6C8(char *boxName, char *splineBoxName);

/**
 * @brief Move a named AI object that already follows a spline onto another one.
 * @param boxName Level object (L3DP box) name of the AI object.
 * @param splineBoxName Name of the spline record to follow.
 * @return The callee's result masked to 8 bits; 0 when nothing was done.
 */
int __cdecl mission_SwitchBoxSplinePath_40B78A(char *boxName, char *splineBoxName);

/**
 * @brief Current hit points of a named level object.
 * @param boxName Level object (L3DP box) name.
 * @return Hit points; 0x7FFFFFFF when the box is missing, is a zone record, or no receiver answered the
 *         hit-point query.
 */
int __cdecl mission_GetBoxLifeCount_40B838(char *boxName);

/**
 * @brief Hit points of a named spawned AI object as a percentage of its maximum.
 * @param boxName Level object (L3DP box) name.
 * @return Percentage (extended precision); 100.0f when there is no AI object.
 */
double __cdecl mission_GetBoxAiHealthPercent_40B8EE(char *boxName);

/**
 * @brief Damage a named level object and return its remaining hit points.
 * @param boxName Level object (L3DP box) name.
 * @param amount Damage to apply (signed).
 * @return Remaining hit points (branch-specific); 0 when the box is not found.
 */
int __cdecl mission_DamageBox_40B94E(char *boxName, int amount);

/**
 * @brief Set the faction of a named spawned object (MSG_EVENT_COMMAND, tag 8).
 * @param boxName Level object (L3DP box) name.
 * @param allegiance Faction value 0..2 (signed check); anything else is ignored.
 */
void __cdecl mission_SetBoxAllegiance_40BADD(char *boxName, int allegiance);

/**
 * @brief Set the homing turn rate used by TIE primary lasers.
 * @param turnRate New value of mission_TieLaserTurnRate_70406C.
 */
void __cdecl mission_SetTieLaserTurnRate_40BB39(float turnRate);

/* ================================================================== */
/*  Speech / music                                                      */
/* ================================================================== */

/**
 * @brief Queue a mission speech cue with no delay.
 * @param cueId Speech cue id (a speech_cue value; the enum is not ported as a C type, so it is passed
 *       as a 32-bit int, same ABI).
 */
void __cdecl mission_PlaySpeechCue_40BB46(int cueId);

/**
 * @brief Queue a mission speech cue after a delay.
 * @param cueId Speech cue id (a speech_cue value passed as a 32-bit int).
 * @param delay Pre-play delay in seconds.
 */
void __cdecl mission_PlaySpeechCueDelayed_40BB5D(int cueId, float delay);

/**
 * @brief Flush the speech queue (speech_FadeOutAndLock_48BAAC), no pause gate.
 */
void __cdecl mission_FadeOutSpeech_40BB76(void);

/**
 * @brief Switch the music using a slot of a named music-switch box.
 * @param boxId Music-switch box name.
 * @param fieldIdx Song slot 0..3; other values do nothing.
 */
void __cdecl mission_TriggerMusicEnter_40BB80(char *boxId, int fieldIdx);

/**
 * @brief Fire the leave-music switch of a named music-switch box.
 * @param boxId Music-switch box name.
 * @param fieldIdx Song slot 0..3; other values do nothing.
 */
void __cdecl mission_TriggerMusicLeave_40BB95(char *boxId, int fieldIdx);

/**
 * @brief Queue a level-event song.
 * @param eventIdx Level-event song index 0..7; values >= 8 are ignored.
 */
void __cdecl mission_QueueEventSong_40BBAA(unsigned int eventIdx);

#ifdef __cplusplus
}
#endif
