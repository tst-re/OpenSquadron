#pragma once

/**
 * @file snd_test_device.h
 * @brief Stand-ins for what the DirectSound output calls: a DirectSound device that keeps the bytes written to it, a
 *        multimedia timer the test fires itself, and the 10 ms hook of the HAL library.
 *
 * The buffer of the device sends no notifications, so the output mixes from the timer callback and nothing runs on
 * another thread.
 */

#include <stdbool.h>
#include <stdint.h>

/** @brief State of the stand-ins. */
struct snd_test_device_state
{
    int openObjects;   /**< DirectSound objects that were created and not released. */
    int timerPeriods;  /**< Timer periods that were set and not reset. */
    bool timerRunning; /**< A timer is set. */
    bool pumpRunning;  /**< The speech pump is registered. */
    bool playing;      /**< The output buffer plays. */
    int bufferBytes;   /**< Size of the output buffer in bytes. */
    int writePosition; /**< End of the last block in the output buffer, in bytes. */
    int frequency;     /**< Rate of the output buffer in Hz. */
    int channels;      /**< Channels of the output buffer. */
    int bitsPerSample; /**< Bits of a value of the output buffer. */
};

/**
 * @brief Makes DirectSound fail to open its device.
 * @param noDevice true = the device does not open.
 */
void snd_test_SetNoDevice(bool noDevice);

/**
 * @brief Calls the timer callback once.
 * @return The block the output wrote to the device, valid until the next call. NULL when it wrote nothing, or not
 *         exactly one block.
 */
const int16_t *snd_test_FireTimer(void);

/** @brief Frees the memory of the stand-in. Call it after the library was stopped. */
void snd_test_FreeDevice(void);

/**
 * @brief Reads the state of the stand-ins.
 * @return A copy of the state.
 */
struct snd_test_device_state snd_test_GetDeviceState(void);
