#pragma once

/**
 * @file snd_test_render.h
 * @brief Runs the sound library without a sound device: starts it, mixes block by block and stops it.
 *
 * The library runs as in the game, from snd_Initialize_593C34 over the timer callback and
 * snd_MixBufferFill_59756E to snd_ShutdownFull_593D46. Only what lies outside it is replaced: a DirectSound device that
 * keeps the mixed bytes, a multimedia timer the test fires itself (the library
 * uses it when the device sends no notifications), and the 10 ms hook of the HAL library. Nothing
 * runs on another thread, so equal calls give equal sound.
 *
 * All tests that need a running library start it, render and stop it through this file. When the output of the library
 * changes, only this file changes with it.
 */

#include <stdbool.h>
#include <stdint.h>

/** @brief Channels of the output; one frame is a value for each. */
#define SND_TEST_CHANNELS 2

/** @brief Largest block snd_test_RenderBlock returns, in frames (44100 Hz). */
#define SND_TEST_MAX_BLOCK_FRAMES 880

/** @brief Arguments of the sound start. */
struct snd_test_settings
{
    int frequency;              /**< Output rate in Hz. */
    uint8_t maxChannels;        /**< Voices of the mixer. */
    uint8_t maxMelodicVoices;   /**< Voices for songs. */
    uint8_t maxStreamingVoices; /**< Voices for effects. */
    uint8_t flags;              /**< Mixer flags. */
    uint16_t config;            /**< Not 0: a scratch buffer for each channel. */
    uint8_t levelFlags;         /**< Output level mode. */
};

/** @brief The settings the game starts with. */
extern const struct snd_test_settings snd_test_GameSettings;

/**
 * @brief Starts the sound library and brings it to a fixed state.
 * @param settings Arguments of the start.
 * @return true on success.
 * @details The start of the library resets only some fields of the voices and leaves the random state as it is, so a
 *          render would depend on what played before. This function clears the voices and sets the random state to its
 *          first value. Call snd_test_Stop before the next start.
 */
bool snd_test_Start(const struct snd_test_settings *settings);

/**
 * @brief Applies changed settings while the device stays open, as the game does for a changed sound option.
 * @param settings Arguments of the new start.
 * @return true on success.
 * @details Unlike the game, it also brings the voices and the random state to the state of snd_test_Start.
 */
bool snd_test_Restart(const struct snd_test_settings *settings);

/** @brief Stops the sound library and closes the device. */
void snd_test_Stop(void);

/**
 * @brief Length of a block, the part of the output the library mixes in one step (about 20 ms).
 * @return Number of frames.
 */
int snd_test_BlockFrames(void);

/**
 * @brief Mixes the next block.
 * @return The block, snd_test_BlockFrames frames of interleaved 16-bit values, valid until the next call. NULL when the
 *         library mixed nothing (paused), or not exactly one block.
 * @details Calls the speech pump twice before the block: the game calls it every 10 ms, and a block lasts 20 ms.
 */
const int16_t *snd_test_RenderBlock(void);

/**
 * @brief Starts the speech streams and sets the speech bank. Call it after snd_test_Start.
 * @param bank Speech bank; stays with the caller and must live until snd_test_StopSpeech. The library reads 1024 bytes
 *             from the start of every stream.
 * @return true on success.
 */
bool snd_test_StartSpeech(void *bank);

/**
 * @brief Closes all speech streams and stops the speech pump. Call it before snd_test_Stop.
 * @return true on success, false when a stream did not end.
 * @details The library waits for the pump without a limit. This function therefore runs the pump until all streams
 *          have ended, and only then calls the library.
 */
bool snd_test_StopSpeech(void);

/**
 * @brief Tells whether any voice of the mixer sounds.
 * @return true while a voice plays or fades out.
 */
bool snd_test_AnyVoiceActive(void);

/** @brief State of the stand-ins, to check that a stop leaves nothing open. */
struct snd_test_device_state
{
    int openObjects;   /**< DirectSound objects that were created and not released. */
    int timerPeriods;  /**< Timer periods that were set and not reset. */
    bool timerRunning; /**< A timer is set. */
    bool pumpRunning;  /**< The speech pump is registered. */
    bool playing;      /**< The output buffer plays. */
    int frequency;     /**< Rate of the output buffer in Hz. */
    int channels;      /**< Channels of the output buffer. */
    int bitsPerSample; /**< Bits of a value of the output buffer. */
};

/**
 * @brief Reads the state of the stand-ins.
 * @return A copy of the state.
 */
struct snd_test_device_state snd_test_GetDeviceState(void);
