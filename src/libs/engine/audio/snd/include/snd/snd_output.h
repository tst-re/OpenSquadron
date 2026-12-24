#pragma once

/**
 * @file snd_output.h
 * @brief Interface between the sound library and the output that plays or stores the mixed sound.
 *
 * The library mixes into a buffer it gets from an output, a table of functions set with snd_SetOutput. The output
 * decides when to mix: it calls snd_MixBufferFill_59756E, which asks for the buffer (lockBuffer), mixes and hands the
 * bytes over (unlockBuffer). The game uses snd_DSoundOutput of the library snd_dsound.
 *
 * An output that mixes on a thread of its own (a timer, a worker thread)
 *  - holds snd_MixSemaphore_6E195C while it calls snd_MixBufferFill_59756E. It takes the semaphore itself:
 *    snd_LockMixer_598530 counts the calls of the game thread only;
 *  - calls snd_ResetFPU_5977CC once on that thread before it mixes;
 *  - takes the semaphore in releaseBuffer and close too, so that no mixing runs while the buffer goes away.
 */

#include <stdbool.h>
#include <stdint.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Functions of an output. Every entry is set. */
typedef struct snd_output
{
    /**
     * @brief Opens the device, makes the buffer and starts mixing.
     * @param window Window of the game, an HWND.
     * @param frequency Rate in Hz.
     * @param stereo In: 1. Out: 0 = mono, 1 = stereo.
     * @param bitsPerSample In: 16. Out: 8 or 16.
     * @param bufferFrames Receives the length of the output buffer in frames.
     * @param deviceName Receives the name of the device, at most 256 bytes with the terminator.
     * @return 0 on success, else an error code that snd_Initialize_593C34 returns.
     */
    char(__fastcall *open)(void *window, unsigned int *frequency, uint8_t *stereo, uint8_t *bitsPerSample,
                           int *bufferFrames, char *deviceName);

    /**
     * @brief Makes a new buffer on the open device and starts mixing, after releaseBuffer (changed settings).
     * @param frequency Rate in Hz.
     * @param stereo 0 = mono, else stereo.
     * @param bitsPerSample 8 or 16.
     * @param bufferFrames Receives the length of the output buffer in frames.
     * @param deviceName Receives the name of the device, at most 256 bytes with the terminator.
     * @return 0 on success, else an error code that snd_Startup_593CC1 returns.
     */
    char(__fastcall *reopen)(unsigned int *frequency, uint8_t *stereo, uint8_t *bitsPerSample, int *bufferFrames,
                             char *deviceName);

    /**
     * @brief Stops mixing and releases the buffer; the device stays open.
     * @return true on success. The library does not use it.
     */
    bool (*releaseBuffer)(void);

    /**
     * @brief Stops mixing and closes the buffer and the device.
     * @return Result of the output. The library does not use it.
     */
    bool (*close)(void);

    /**
     * @brief Gives the buffer to mix into. Called by snd_MixBufferFill_59756E.
     * @param buffer Receives the buffer; it stays with the output and is valid until unlockBuffer.
     * @param byteCount Receives the number of bytes to mix. The library rounds it up to whole mix steps
     *                  (snd_TicksPerBuffer_7CCBCC frames each), and the buffer must have room for them.
     * @return 1 when there is something to mix, 0 when not (also while snd_OutputPaused_6E1964 is set).
     */
    char(__fastcall *lockBuffer)(void **buffer, int *byteCount);

    /**
     * @brief Takes over the mixed bytes. Called after every lockBuffer that returned 1.
     * @param byteCount Number of mixed bytes.
     * @return 1 on success, 0 on failure. The library does not use it.
     */
    char(__fastcall *unlockBuffer)(unsigned long byteCount);

    /**
     * @brief Starts to call the speech pump every 10 ms. Works without an open device.
     * @param pump Function of the library to call.
     * @return 1 on success, 0 on failure. The library does not use it.
     */
    char(__fastcall *startStreamPump)(void (*pump)(void));

    /**
     * @brief Stops the calls of the speech pump.
     * @param pump The function given to startStreamPump.
     */
    void(__fastcall *stopStreamPump)(void (*pump)(void));
} snd_output;

/**
 * @brief Sets the output of the library.
 * @param output Table of the output; stays with the caller and must live as long as the library uses it. NULL = no
 *               output: snd_Initialize_593C34 and snd_Startup_593CC1 then return an error, and speech streams do not
 *               play.
 * @note Call it while the library is stopped: before snd_Initialize_593C34 and before snd_StreamInit_59DAAF.
 */
void snd_SetOutput(const snd_output *output);

/**
 * @brief Mixer lock, count 1. The library makes it before it opens the output and closes it after the output closed.
 */
extern HANDLE snd_MixSemaphore_6E195C;

/**
 * @brief 1 = the game is not the active application: the output plays and mixes nothing.
 * @details Set by snd_SetOutputPaused_59878C, cleared by the library before it opens the output. An output only
 *          reads it.
 */
extern char snd_OutputPaused_6E1964;

/**
 * @brief Mixes what the output has room for: asks it for the buffer, mixes step by step and hands the bytes over.
 * @details Does nothing until the library is started. See the notes on threads at the top of this file.
 */
void snd_MixBufferFill_59756E(void);

/**
 * @brief Sets the x87 of the calling thread to the 24-bit precision the mixer runs with.
 */
void snd_ResetFPU_5977CC(void);

#ifdef __cplusplus
}
#endif
