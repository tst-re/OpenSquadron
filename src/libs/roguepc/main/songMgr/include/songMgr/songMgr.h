/**
 * @file songMgr.h
 * @brief Public API of the songMgr (music / song manager) module.
 *
 * Original: D:\Scoundrel\Code\RoguePC\src\main\SongMgr.c
 *
 * The song manager owns per-level music selection, cross-fade
 * transitions, a dynamic advance state-machine (loop / fade-out /
 * counter-driven progression) and an 8-way page cache over the snd
 * SongPage layer. Boxes in the level (L3DP music-switch boxes) drive
 * enter/leave song changes through the Trigger* / HandleMusicSwitchBox
 * entry points.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>

#include "songMgr/songMgr_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* -- lifecycle --------------------------------------------------------- */
/**
 * @brief Initialize the song manager for the current level.
 * @return Always 1.
 * @details Calls Reset(1), loads instrument 0x1D from the AudioGroup, registers samples 53/54/55/60
 *          unconditionally, plus level-specific samples (case 3=58, case 8=57, case 9=58+59, case
 *          18=59); then, on every level, loads instrument 0x1E + sample 89.
 */
char  __cdecl songMgr_InitForLevel_488870(void);
/**
 * @brief Clear the entire songMgr state cluster + 8-slot page cache.
 * @param clearCurrent 1 = full reset (drops the current song); 0 = soft reset (keeps current).
 * @details If clearCurrent != 0, also resets NextSong.sid + CurrentSong.sid to -1 and clears
 *          TransitionPending. Re-arms the cache slots and the SectionCounterBase.
 *
 * Original: SongMgr.c
 */
void  __cdecl songMgr_Reset_488B55(char clearCurrent);
/**
 * @brief Stop both the active song page and the in-flight handle, cancel any pending audio (-1 = all),
 *        then full Reset(1).
 * @return Always 1.
 */
char  __cdecl songMgr_Shutdown_488C9B(void);
/**
 * @brief Public entry: wraps songMgr_LoadSongTable.
 * @return Always 1.
 */
char  __cdecl songMgr_BuildSongList_488CD7(void);
/**
 * @brief Walk the level's L3DP music-switch boxes and preload all referenced songs.
 * @details For each L3DP box with flag 0x80 (mask of box[13]), marks the 4 song refs
 *          (enter/choice1/fallback/leave at box[15..18]) as needed; sorts the resulting set by
 *          songMgr_SongTable_5FB4D0[i].priority and preloads each via audio_SetInstrument_45D488 +
 *          audio_LoadSong_45D4B4.
 *
 * Original: SongMgr.c
 */
void  __cdecl songMgr_LoadSongTable_488CE3(void);
/**
 * @brief Look up the default song-table index for a level.
 * @param levelId Level enum / id (used as songMgr_LevelSongIds_5FB600 index).
 * @return Song-table index (0-based).
 * @details Searches songMgr_SongTable_5FB4D0[i].pageId for the value
 *          songMgr_LevelSongIds_5FB600[levelId]; the caller treats the returned i as a 0-based
 *          song-table index.
 *
 * Original: SongMgr.c
 */
int   __cdecl songMgr_FindSongIdxByLevelId_489104(int levelId);
/**
 * @brief Reissue the StartSong via DispatchTransition.
 * @return 1 on dispatch, 0 if not initialized.
 * @details No-op if Initialized == 0. Copies StartSong into the in-flight handle slot + CurSong,
 *          dispatches, then mirrors sid back into StartSong.
 */
char  __cdecl songMgr_RestartCurrentSong_489141(void);

/* -- transition + page cache ------------------------------------------ */
/**
 * @brief Build and dispatch a snd_PageTransitionRequest for the currently-staged next song.
 * @details Manages the 8-slot page cache: if the desired (program,pageId) is cached + active, restarts
 *          it; else evicts the oldest slot and starts a fresh page. Reads transition-mode flags from
 *          PendingSong.advFlag1..4.
 */
void  __cdecl songMgr_DispatchTransition_48918E(void);
/**
 * @brief Locate a cache slot by composite key.
 * @param program Program id.
 * @param pageId Page id.
 * @return Slot pointer on hit, NULL on miss.
 * @details Linear scan over the 8 slots; matches when key == (program << 16) | pageId.
 *
 * Original: SongMgr.c
 */
songMgr_PageCacheSlot *__cdecl songMgr_FindCachedPage_4896EA(uint16_t program, uint16_t pageId);
/**
 * @brief Increment the age counter on every non-empty cache slot.
 *
 * Original: SongMgr.c
 */
void  __cdecl songMgr_AgeAllPages_48973F(void);
/**
 * @brief If the page cache is full, find the oldest slot by age, stop its song, and mark the slot
 *        empty.
 * @details No-op when PageCacheCount < 8.
 *
 * Original: SongMgr.c
 */
void  __cdecl songMgr_EvictOldestPage_48978B(void);
/**
 * @brief Insert (or refresh) a cache slot for the currently playing song (CurrentSong.program /
 *        CurrentSong.pageId).
 * @param slotFlag Flag stored in the slot (PendingSong.advFlag2); a reused slot with flag 1 is stopped
 *       with a ramp first.
 * @details First tries to refresh an existing slot whose key matches; else takes the first empty (-1)
 *          slot. Stores sid as the handle and resets age.
 *
 * Original: SongMgr.c
 */
void  __cdecl songMgr_InsertCachedPage_489810(char slotFlag);
/**
 * @brief Mark a cache slot empty: key=-1, handle=0, age=0; decrement PageCacheCount.
 * @param slot Cache slot to release.
 *
 * Original: SongMgr.c
 */
void  __cdecl songMgr_ReleasePageSlot_489933(songMgr_PageCacheSlot *slot);
/**
 * @brief Stop every cached page, broadcast a cc-ramp over fadeSec seconds (covers both the playing sid
 *        and the in-flight handle), then full Reset(1).
 * @param fadeSec Fade duration in seconds (converted to ms internally).
 */
void  __cdecl songMgr_FadeOutAndReset_489961(float fadeSec);

/* -- per-frame tick + advance state-machine --------------------------- */
/**
 * @brief Per-frame tick.
 * @param dt Delta time in seconds.
 * @details On first call (Initialized==0) builds a default song-config and dispatches BeginSong. If a
 *          transition is pending, observes the page-handle activation; otherwise calls TickAdvance(dt).
 */
void  __cdecl songMgr_Tick_489A15(float dt);
/**
 * @brief Sub-tick: advance fade timers, observe loop section counter, process fade-out section
 *        transitions, and evaluate the AdvanceCondition.
 * @param dt Delta time in seconds.
 *
 * Original: SongMgr.c
 */
void  __cdecl songMgr_TickAdvance_489B9F(float dt);
/**
 * @brief Predicate: are the box-info advance conditions satisfied?
 * @return true if all enabled conditions are met.
 * @details Tests AdvanceLogicEnabled + (AdvKeyIdx OR AdvCounterIdx). When AdvKeyIdx != 0, requires
 *          mission_GameSystemFlags[AdvKeyIdx] == AdvKeyState. When AdvCounterIdx != 0, requires
 *          mission_Counters [AdvCounterIdx] to be on the correct side of AdvCounterTarget.
 *
 * Original: SongMgr.c
 */
bool  __cdecl songMgr_IsAdvanceConditionMet_489DA2(void);
/**
 * @brief Commit the pending box-info song (BoxSwitchSong) to the full song-state.
 * @param makeStateDirty Value written to StateDirty.
 * @details Drops the cache slot for the prior box program/pageId, rewrites every Stack entry's
 *          program/pageId to the box's, copies BoxSwitchSong into NextSong / CurSong / StartSong,
 *          clears BoxInfoPending, and sets StateDirty := makeStateDirty.
 *
 * Original: SongMgr.c
 */
void  __cdecl songMgr_CommitPendingBoxSong_489E58(char makeStateDirty);
/**
 * @brief State-machine step driving NextSong selection.
 * @details Branches: BoxSongQueued (commit QueuedSong), AdvanceLogic loop (apply LoopMaxBars / random
 *          range), RestartPending (rebuild from CurSong / CandidateSong with default cc/section),
 *          AdvanceDirty (re-evaluate condition + write NextSong). Triggers CommitPendingBoxSong(0) when
 *          the BoxInfoPending hand-off matches the current playing key.
 *
 * Original: SongMgr.c
 */
void  __cdecl songMgr_AdvanceState_489F71(void);
/**
 * @brief If the advance condition is met, set advance-active flags and pick the next song from
 *        AdvFallbackIdx (with CfgAdvFallbackIdx as fallback).
 * @return true if the advance was applied, false if condition not met.
 * @details On a 1-valued pick, copies CurrentSong into CandidateSong; otherwise builds CandidateSong
 *          from the SongTable[v1 - 2] entry.
 */
bool  __cdecl songMgr_TryAdvanceCondition_48A49A(void);

/* -- box / stack entry points ----------------------------------------- */
/**
 * @brief Initialize the song state from a 64-byte box-info config and dispatch the initial transition.
 * @param cfg Pointer to a 64-byte box-info struct.
 * @details Writes StartSong (via cfg->songIdx song-table idx), the BoxInfo config block, then calls
 *          DispatchTransition; mirrors sid back to StartSong.sid and into CurSong.
 */
void    __cdecl songMgr_BeginSong_48A571(songMgr_BoxConfig *cfg);
/**
 * @brief Queue a box-driven song (program, pageId) for the next AdvanceState pass.
 * @param program Song program id.
 * @param pageId Song page id.
 * @param unusedArg3 Pushed by every caller (always 0); not read.
 * @param unusedArg4 Pushed by every caller (always 1); not read.
 * @details Builds QueuedSong with program/pageId/cc=127/section flags=defaults and sets BoxSongQueued +
 *          StateDirty.
 */
void    __cdecl songMgr_QueueBoxSong_48A6D1(uint16_t program, uint16_t pageId, int unusedArg3, int unusedArg4);
/**
 * @brief Look up an event-song page id from songMgr_EventSongPageIds_5FB618[eventIdx] and queue it via
 *        QueueBoxSong.
 * @param eventIdx Level-event index, 0..7.
 * @details For eventIdx == 3 the program is 30; otherwise 29. Indices outside 0..7 (signed compare) are
 *          ignored.
 */
void    __cdecl songMgr_QueueLevelEventSong_48A737(int eventIdx);
/**
 * @brief Apply an L3DP music-switch box trigger (enter or leave).
 * @param boxConfig Pointer to a 64-byte L3DP music-switch box config.
 * @return Always 0.
 * @details Reads boxConfig->enterFlag: 1 = enter (StackPush + write CurSong from box fields), 0 = leave
 *          (StackPop + write CurSong from popped fields). Then mirrors box-info fields (fades / loop
 *          config / advance-key state) into the state cluster and sets NextSongPending + StateDirty.
 */
char    __cdecl songMgr_HandleMusicSwitchBox_48A790(songMgr_BoxConfig *boxConfig);
/**
 * @brief Push the current CurSong onto the song-stack.
 * @details Stores sid/program/pageId/sectionRef/sectionByte at songMgr_Stack[StackPtr++], asserts
 *          StackPtr < 8.
 *
 * Original: SongMgr.c
 */
void    __cdecl songMgr_StackPush_48AA5C(void);
/**
 * @brief Pop the top of the song-stack into CandidateSong.
 * @details Decrements StackPtr, copies songMgr_Stack[StackPtr] fields into CandidateSong; asserts
 *          StackPtr != 0.
 *
 * Original: SongMgr.c
 */
void    __cdecl songMgr_StackPop_48AB06(void);
/**
 * @brief Pick a song from an L3DP music-switch box and queue it as the pending box-info song (deferred
 *        dispatch).
 * @param boxName L3DP box name.
 * @param fieldIdx Field selector (0..3).
 * @details Looks up the box via l3d_FindBoxByName_4CBA48(boxName); asserts box->baseType == 16.
 *          fieldIdx selects which song reference to read (0=enter, 1=choice1, 2=fallback, 3=leave). On
 *          valid (id-2 >= 0), populates BoxSwitchSong and sets BoxInfoPending. The cc-ramp times are
 *          the box seconds * 1000, truncated to 64 bits and stored as 16 bits.
 */
void    __cdecl songMgr_TriggerEnterMusicSwitch_48ABB1(const char *boxName, int fieldIdx);
/**
 * @brief Find a song-table index matching either pageId in songMgr_SongTable_5FB4D0[i].pageId OR
 *        program in songMgr_SongTable_5FB4D0[i].program.
 * @param program Song program id.
 * @param pageId Song page id.
 * @return Matching index.
 * @details The loop exits when EITHER pair element matches; the returned index is the first row whose
 *          program OR pageId aligns. No -1 sentinel. Both compares are on the zero-extended 16-bit
 *          values.
 *
 * Original: SongMgr.c
 */
int     __cdecl songMgr_FindSongIdxByPair_48AD25(uint16_t program, uint16_t pageId);
/**
 * @brief Pick a song from an L3DP music-switch box and apply it immediately via
 *        CommitPendingBoxSong(1).
 * @param boxName L3DP box name.
 * @param fieldIdx Field selector (0..3).
 * @details Identical to songMgr_TriggerEnterMusicSwitch up to the fade-ramp write, then calls
 *          CommitPendingBoxSong(1) so the song is committed to NextSong / CurSong / StartSong on the
 *          same frame. Unlike the enter trigger, there is no pause check.
 */
void    __cdecl songMgr_TriggerLeaveMusicSwitch_48AD7A(const char *boxName, int fieldIdx);

#ifdef __cplusplus
}
#endif
