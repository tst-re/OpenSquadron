#pragma once

/**
 * @file speech_cues.h
 * @brief SPEECH module -- the 16-entry voice-line queue and its gates.
 *
 * Gameplay code queues lines with speech_PlayConditional_48B44B (append) or
 * speech_PlayConditionalNext_48B5C5 (insert at the head); speech_TickHook_48B717
 * plays them one after another. The gates:
 *   - disabled (speech_StopAndDisable_48BA8D ... speech_Reenable_48BADB): every
 *     line is rejected;
 *   - locked (speech_FadeOutAndLock_48BAAC or a line with
 *     SPEECH_FLAG_LOCK_AFTER): only SPEECH_FLAG_OVERRIDE_LOCK lines pass;
 *   - paused (speech_Pause_48BAEE ... speech_Resume_48BB04): queued lines wait,
 *     except SPEECH_FLAG_PLAY_WHILE_PAUSED lines once the fade-out is done;
 *   - game_Options_704240 bit 0x8 (speech volume 0): every line is rejected.
 *
 * Original source file: RoguePC\src\main\Speech.c.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Queue-entry flag bits (16-bit; passed in a 32-bit argument slot).
 *
 * Original: speech_QueueFlag (enum __bitmask : unsigned __int16).
 */
typedef uint16_t speech_QueueFlag;

#define SPEECH_FLAG_SUBTITLES_SHOW    0x1  /**< Show the subtitle unless subtitles are off (game_Options_704240 bit 0x10). */
#define SPEECH_FLAG_DUCK_MUSIC        0x2  /**< Duck music / SFX under the line; the first line gets at least 0.5 s delay. */
#define SPEECH_FLAG_DUCK_MUSIC_ALT    0x4  /**< Same test as 0x2 (both bits are checked together); no caller sets it. */
#define SPEECH_FLAG_IDLE_ONLY         0x8  /**< Queue only when no line is queued. */
#define SPEECH_FLAG_PREEMPT           0x10 /**< Stop the current line and empty the queue first. */
#define SPEECH_FLAG_LOCK_AFTER        0x20 /**< Lock the queue after this line (even when the queue was full). */
#define SPEECH_FLAG_OVERRIDE_LOCK     0x40 /**< Pass the lock gate. */
#define SPEECH_FLAG_PLAY_WHILE_PAUSED 0x80 /**< May start while the game is paused (after the fade-out). */

/**
 * @brief Empty the queue and forget the current channel (no stream is stopped).
 */
void __cdecl speech_ResetQueue_48B0A0(void);

/**
 * @brief Append a line to the queue if the gates allow it.
 * @param cue Speech cue id; >= 756 and 652 (no line) are ignored.
 * @param volume Line volume 0..127.
 * @param delay Seconds before the line starts, after the previous one.
 * @param flags SPEECH_FLAG_* bits.
 */
void __cdecl speech_PlayConditional_48B44B(int cue, char volume, float delay, speech_QueueFlag flags);

/**
 * @brief Queue a line unless the mission is paused.
 * @param cue Speech cue id.
 * @param volume Line volume 0..127.
 * @param delay Seconds before the line starts.
 * @param idleOnly Nonzero: only when no line is queued.
 * @details Nothing happens while mission_PauseFlag_704D28 is nonzero. With idleOnly set the line is
 *          queued only when the queue is empty, with SPEECH_FLAG_IDLE_ONLY; otherwise with no flags. No
 *          callers in the shipped game.
 */
void __cdecl speech_PlayUnlessPaused_48B3FD(int cue, char volume, float delay, uint8_t idleOnly);

/**
 * @brief Insert a line at the head of the queue so it plays next.
 * @param cue Speech cue id.
 * @param volume Line volume 0..127.
 * @param delay Seconds before the line starts.
 * @param flags SPEECH_FLAG_* bits.
 * @details Same gates as speech_PlayConditional_48B44B without the cue range and no-line checks. The
 *          entry goes to (readIdx + 15) % 16, which becomes the new read cursor, and the delay timer
 *          always takes the (possibly raised) delay.
 */
void __cdecl speech_PlayConditionalNext_48B5C5(int cue, char volume, float delay, speech_QueueFlag flags);

/**
 * @brief Nonzero when the queue cursors are equal and nothing plays.
 */
int __cdecl speech_IsIdle_48BA54(void);

/**
 * @brief Stop the current line, empty the queue and reject new lines.
 */
void __cdecl speech_StopAndDisable_48BA8D(void);

/**
 * @brief Fade the current line out (0.5 s), empty the queue and lock it.
 */
void __cdecl speech_FadeOutAndLock_48BAAC(void);

/**
 * @brief Clear the locked and disabled flags.
 */
void __cdecl speech_Reenable_48BADB(void);

/**
 * @brief Enter pause: set the paused flag and fade the current line out.
 */
void __cdecl speech_Pause_48BAEE(void);

/**
 * @brief Leave pause: clear the paused flag.
 */
void __cdecl speech_Resume_48BB04(void);

/**
 * @brief Cue of the line playing now, optionally with its remaining time.
 * @param outRemaining When non-NULL and a line plays: stream duration - position.
 * @return The cue (0..755), or -1 when nothing plays.
 */
int __cdecl speech_GetCurrentSample_48BB10(float *outRemaining);

#ifdef __cplusplus
}
#endif
