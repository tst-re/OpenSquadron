#pragma once

/**
 * @file speech.h
 * @brief SPEECH module -- streamed voice playback, volumes and the line queue.
 *
 * The voice lines live in one speech package (resource "speech") that is
 * played through the snd stream codec on 8 round-robin stream slots. Callers
 * see 1-based channels (slot + 1; 0 = none). speech_Startup_48AF00 brings the
 * streamer up, speech_PlaySample_48B10D starts one line, speech_IsPlaying_48B2D5
 * / speech_StopByHandle_48B2A0 track and stop it. The biography voice-over
 * (queue.h) drives this layer directly.
 *
 * Gameplay lines go through the queue declared in speech_cues.h
 * (speech_PlayConditional_48B44B and friends), drained once per frame by
 * speech_TickHook_48B717, which also ducks the music under dialogue and fades
 * the current line out on pause / mission end. This header includes
 * speech_cues.h, so one include gives the whole module API.
 *
 * Volumes: speech_SetUserVolume_48B3CC sets the options slider value
 * (game_Volumes_704250[GAME_VOLUME_SPEECH]); speech_SetVolumeScale_48B312 sets a
 * runtime scale (cutscene fade, biography voice). The effective volume is their
 * product.
 *
 * Original source file: RoguePC\src\main\Speech.c.
 */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Start the streamer, load the speech package and reset all state.
 * @param packageId Package index; only 0 exists (assert otherwise, then continues).
 * @param masterVolume User speech volume 0..127.
 * @return Result of snd_StreamCacheFormat_59DA6A (0 when the streamer is not initialised).
 *
 * Original: Speech.c
 */
char __cdecl speech_Startup_48AF00(uint8_t packageId, uint8_t masterVolume);

/**
 * @brief Shut the streamer down and release the speech package.
 * @details @return 1.
 */
char __cdecl speech_Shutdown_48B0D8(void);

/**
 * @brief Start one voice line on the next round-robin stream slot.
 * @param cue Speech cue id (0..755).
 * @param volume Line volume 0..127 before scaling.
 * @return 1-based channel, or 0 when rejected or the stream did not open.
 *
 * Original: Speech.c
 */
char __cdecl speech_PlaySample_48B10D(int cue, uint8_t volume);

/**
 * @brief Stop a 0-based stream slot and mark it free.
 * @param slot 0-based slot (0..7).
 * @details No-op for a free slot; the stream is closed only while it is still active, the slot is freed
 *          either way.
 *
 * Original: Speech.c
 */
void __cdecl speech_StopSlot_48B1C8(uint8_t slot);

/**
 * @brief Stop all 8 slots and rewind the round-robin slot (no callers in the shipped game).
 */
void __cdecl speech_StopAllSlots_48B225(void);

/**
 * @brief Stop the most recently started slot and step the round-robin slot back (no callers in the
 *        shipped game).
 */
void __cdecl speech_StopLastSlot_48B260(void);

/**
 * @brief Stop a 1-based channel.
 * @param channel 1-based channel; 0 and values above 8 are ignored.
 *
 * Original: Speech.c
 */
void __cdecl speech_StopByHandle_48B2A0(uint8_t channel);

/**
 * @brief Tell whether a 1-based channel still plays.
 * @param channel 1-based channel; 0 means none.
 * @return 0 for channel 0 or a free slot, else the byte returned by snd_IsSoundActive_59D527.
 *
 * Original: Speech.c
 */
int __cdecl speech_IsPlaying_48B2D5(uint8_t channel);

/**
 * @brief Set the runtime volume scale and re-apply it to playing channels.
 * @param scale Volume scale (1.0 = full).
 * @details Effective volume = user volume * scale (stored as float). Every channel whose
 *          speech_IsPlaying_48B2D5 byte equals 1 gets ftol(stored volume * effective).
 *
 * Original: Speech.c
 */
void __cdecl speech_SetVolumeScale_48B312(float scale);

/**
 * @brief Push a codec volume to a 1-based channel.
 * @param channel 1-based channel.
 * @param volume Codec volume 0..127.
 * @details No-op for a free slot; otherwise snd_StreamCodecSetVolume_59D56F(handle, volume, 0x40, 0,
 *          0).
 *
 * Original: Speech.c
 */
void __cdecl speech_SetChannelVolume_48B397(uint8_t channel, uint8_t volume);

/**
 * @brief Set the user speech volume and refresh playing channels.
 * @param volume User speech volume 0..127 (game_Volumes_704250[GAME_VOLUME_SPEECH]).
 * @details User volume = volume / 127.0f, then speech_SetVolumeScale_48B312 with the current scale.
 */
void __cdecl speech_SetUserVolume_48B3CC(uint8_t volume);

/**
 * @brief Per-frame update: music ducking, queue playback and fade-out.
 * @param deltaTime Frame time in seconds.
 */
void __cdecl speech_TickHook_48B717(float deltaTime);

/** @brief Nonzero while the music and SFX aux sends are ducked under speech
 *  (gameLoop_EnterPause_46B1A4 clears it). Original: 0x7041CE. */
extern char speech_MusicDuckActive_7041CE;

#ifdef __cplusplus
}
#endif

#include "speech/speech_cues.h"
