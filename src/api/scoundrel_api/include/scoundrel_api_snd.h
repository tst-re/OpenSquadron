/**
 * @file scoundrel_api_snd.h
 * @brief scoundrel_api snd group (MusyX song renderer + speech decoder). Included by scoundrel_api.h.
 *
 * Single-instance, not thread-safe; scoundrel_snd_Shutdown releases all state.
 */
#ifndef SCOUNDREL_API_SND_H
#define SCOUNDREL_API_SND_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Load the AudioGroup files (proj/pool/sdir/samp) from @p dir and
 *        init the offline renderer.
 *
 * No group is registered here: snd_InitInstrument_596DB2 pushes onto the
 * 16-entry snd_LoadedInstruments_7C3B80 stack without a bound check (same
 * as the game, which never loads more than a few groups), and proj.SND
 * holds more groups than that. scoundrel_snd_StartSong registers only the
 * group of the song it starts.
 *
 * @return 1 on success, 0 on any file / init failure.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_LoadAudioGroup(const char *dir);

/**
 * @brief Activate a song page for (program, pageId) using a caller-supplied
 *        .SNG, and bring it to full volume.
 *
 * Resets the registries (offline shutdown + init), registers only the
 * audio group @p program, then starts the page.
 *
 * @return 1 on success, 0 if not loaded / the group is not in proj.SND /
 *         activation failed.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_StartSong(int program, int pageId, const uint8_t *sng, int len);

/** @brief Render granularity in stereo frames (one sequencer tick). */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_GetTicksPerBuffer(void);

/**
 * @brief One-pass-complete signal for the active song.
 *
 * Lets a caller render exactly one pass of a looping song instead of guessing a
 * length. Returns the active page's loop count (0 = still in the first
 * pass; >= 1 = it has looped back at least once), or -1 if no page is active
 * (a non-looping song reached its end and deactivated). Stop rendering when the
 * result is non-zero.
 *
 * @return 0 first pass, >=1 looped, -1 ended (no active page).
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_SectionCounter(void);

/**
 * @brief Render up to @p frames stereo frames of the active song into
 *        @p out (interleaved i16), in whole ticks-per-buffer chunks.
 * @return Number of stereo frames actually written.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_RenderPcm(int16_t *out, int frames);

/**
 * @brief Render the song's release tail (the natural decay after the last
 *        notes), without advancing the sequencer.
 *
 * Call after RenderPcm reaches the song's end/loop point to finish a one-shot
 * render gracefully instead of cutting while voices still ring (the game lets
 * them decay). The first call forces every active mixer channel into its ADSR
 * release; subsequent calls just keep mixing. Returns 0 once all channels have
 * decayed to silence (tail complete).
 *
 * @param out    Destination interleaved i16 buffer.
 * @param frames Max stereo frames to produce this call.
 * @return Frames written, or 0 when the tail is finished.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_RenderTail(int16_t *out, int frames);

/**
 * @brief Load the packed "speech" resource and cache its format table.
 *
 * Tears down any active engine state, slurps @p path (the in-game
 * resources/game/data/speech file), brings up the offline mixer + voice
 * pool (snd_RenderInit, which also runs snd_StreamInit once per process),
 * then caches the big-endian TOC via snd_StreamCacheFormat.
 *
 * @param path  Path to the "speech" resource file.
 * @return Number of dialogue entries (TOC entry count), or 0 on failure.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_LoadSpeech(const char *path);

/** @brief Number of dialogue entries from the last scoundrel_snd_LoadSpeech. */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_SpeechEntryCount(void);

/**
 * @brief Decode one speech entry fully to mono 16-bit PCM at its native rate.
 *
 * Opens the entry through the real streaming driver
 * (snd_StreamCodecOpen -> codec_StreamSlotInit), then drives the codec
 * (codec_StreamAdvance) and drains the decoded PCM ring (the consumption the
 * mixer would do) into @p out until the stream ends. The ring carries raw
 * decoded PCM -- the mixer-side volume is not applied here -- so this yields
 * the entry's pristine waveform.
 *
 * @param entryIdx    TOC entry index (0 .. SpeechEntryCount-1).
 * @param out         Destination i16 mono buffer.
 * @param maxSamples  Capacity of @p out in samples.
 * @param outRate     Receives the entry's sample rate (8000 or 16000).
 * @return Samples written, or 0 on failure.
 */
SCOUNDREL_API_EXPORT int __cdecl scoundrel_snd_DecodeSpeech(int entryIdx, int16_t *out, int maxSamples, int *outRate);

/** @brief Tear down the renderer and free all AudioGroup / song / speech buffers. */
SCOUNDREL_API_EXPORT void __cdecl scoundrel_snd_Shutdown(void);

#ifdef __cplusplus
}
#endif

#endif /* SCOUNDREL_API_SND_H */
