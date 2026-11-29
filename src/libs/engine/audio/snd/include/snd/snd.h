#pragma once

/**
 * @file snd.h
 * @brief Sound subsystem stubs.
 *
 * The full @c snd_* namespace (~150 fns: mixer, channels, streams,
 * music) is deferred indefinitely (see [[Status]]). M14.2 needs two
 * entry points to satisfy @c title_ShowIntroSplash_45B1F2's drain
 * sequence; both are no-op stubs that match the binary's
 * "snd not initialised" early-return semantics.
 *
 * Forward-looking home for future @c snd_* bodies.
 *
 * Original namespace: snd.c (binary).
 */

#include <stdint.h>
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Stop all sound playback.
 * @details Locks the mixer, stops all songs / streams / music, then unlocks. No-op when the sound
 *          subsystem is not initialized.
 */
void snd_StopAll_592E45(void);

/**
 * @brief Poll the sound mixer; report whether all channels are idle.
 * @return Non-zero when the mixer is idle (or the subsystem is not initialized); 0 while any channel is
 *         still active.
 */
int snd_PollMixer_593788(void);

/**
 * @brief Start the sound system: create the DirectSound device, then initialise the mixer with the
 *        negotiated rate.
 * @param frequency Requested rate (ECX); negotiated in place.
 * @param maxChannels Voice channels, clamped to 64 (DL).
 * @param maxMelodicVoices Stored in snd_MaxMelodicVoices_7DE910.
 * @param maxStreamingVoices Stored in snd_MaxStreamingVoices_7CCBC8.
 * @param flags Device flags.
 * @param config Mixer config word.
 * @param levelFlags Level flags.
 * @param hwnd Window handle for the cooperative level.
 * @return 0 on success, else the device error.
 */
int __fastcall snd_Initialize_593C34(int frequency, uint8_t maxChannels, char maxMelodicVoices,
                                     char maxStreamingVoices, char flags, uint16_t config,
                                     char levelFlags, int hwnd);

/**
 * @brief Restart the sound system on an existing DirectSound device (format negotiation only), then
 *        initialise the mixer.
 * @param frequency Requested rate (ECX); negotiated in place.
 * @param maxChannels Voice channels, clamped to 64 (EDX).
 * @param maxMelodicVoices Stored in snd_MaxMelodicVoices_7DE910.
 * @param maxStreamingVoices Stored in snd_MaxStreamingVoices_7CCBC8.
 * @param config Mixer config word.
 * @param levelFlags Level flags.
 * @return 0 on success, else the driver error.
 * @details Paired with snd_ShutdownKeepDevice_593D7B by app_ApplySettings_588070.
 */
int __fastcall snd_Startup_593CC1(unsigned int frequency, int maxChannels, char maxMelodicVoices,
                                  char maxStreamingVoices, uint16_t config, char levelFlags);

/**
 * @brief Full sound shutdown: release the DirectSound device and the mixer (exit and fatal paths).
 */
void snd_ShutdownFull_593D46(void);

/**
 * @brief Partial sound shutdown that keeps the DirectSound device (display-mode change path).
 * @details Releases the secondary buffer + mixer, frees the FPU reverb buffer if allocated, then marks
 *          the subsystem down.
 */
void snd_ShutdownKeepDevice_593D7B(void);

/**
 * @brief Initialise the mixer-side state and mark the sound system initialised.
 * @param frequency Negotiated mix rate in Hz.
 * @return Always 0.
 */
int snd_InitMixer_593BCA(int frequency);

/**
 * @brief Free voices on every channel and stop active hardware channels.
 * @param keepStreamingVoices Non-zero keeps voices with streamFlag set; zero stops every voice (CL).
 * @details Loops the channels below snd_MaxChannels_7DA3A0. A voice with programBase != 0 that is not
 *          spared is released (FreeVoiceSlot, then programBase / flags / priority / age cleared again).
 *          Channels without a voice, and released ones, get snd_ChanIface_StopIfActive_598698; spared
 *          voices are skipped. Without it the quit-teardown wait (audio_WaitAndFree -> while
 *          (!snd_PollMixer())) never completes once audio is playing.
 *
 * Original: snd.c
 */
void __fastcall snd_StopMusic_592F51(char keepStreamingVoices);

/**
 * @brief Read one entry of the 16-entry channel flag table.
 * @param channel Index; only the low 4 bits are used (CL).
 * @return Flag byte.
 */
uint8_t __fastcall snd_GetChannelFlag_593044(uint8_t channel);

/**
 * @brief Write one entry of the 16-entry channel flag table.
 * @param channel Index; only the low 4 bits are used (CL).
 * @param value Flag byte (DL).
 */
void __fastcall snd_SetChannelFlag_593060(uint8_t channel, uint8_t value);

/**
 * @brief &snd_Frequency_7DE700 when initialised, else NULL.
 */
int *snd_GetActiveFrequencyPtr_593B74(void);

/**
 * @brief LecShare module cleanup callback (empty shutdown hook when up).
 * @param self Unused parameter block (ECX; __thiscall in the binary).
 */
void __fastcall snd_Cleanup_593B8D(void *self);

/**
 * @brief LecShare module tick callback (mixer lock around an empty tick).
 * @return 0 when the sound system is down, else the unlock result.
 */
int snd_LecShareTick_593BAB(void);

/* ------------------------------------------------------------------ */
/*  CC-ramp volume control (snd_api.c)                                 */
/* ------------------------------------------------------------------ */

/**
 * @brief Public locked CC ramp scheduler (no completion action).
 * @param targetValue Target 0..127 (CL).
 * @param durationQ Ramp length (DX).
 * @param slot Ramp slot or class key 250..255.
 * @details If initialised: mixer lock, snd_CcRampSet_593097(target, duration, slot, 0, 0), unlock.
 *          Despite the name it sends no MIDI command.
 */
void __fastcall snd_SendCommand_5933DA(uint8_t targetValue, uint16_t durationQ, uint8_t slot);

/**
 * @brief Ramp the master music and/or SFX volume.
 * @param volume 7-bit target (CL).
 * @param durationQ Ramp length (DX).
 * @param setMusic Non-zero -> ramp slot 0x15.
 * @param setSfx Non-zero -> ramp slot 0x16.
 * @return snd_Initialized_6E1940 (1 when the ramps were scheduled, else 0).
 * @details Slot 0x15 is the master of voices without streamFlag (music), slot 0x16 the master of voices
 *          with streamFlag (SFX).
 */
int __fastcall snd_SetVolume_593414(uint8_t volume, uint16_t durationQ, char setMusic, char setSfx);

/**
 * @brief Set the global mute flag.
 * @param mute Non-zero mutes the mixer output (CL).
 */
void __fastcall snd_SetMute_593084(char mute);

#ifdef __cplusplus
}
#endif
