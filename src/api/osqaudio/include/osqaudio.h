/**
 * @file osqaudio.h
 * @brief C interface of osqaudio.dll, the sound library of the game for external tools.
 *
 * The DLL holds the sound library the game links (src/libs/engine/audio/snd) and mixes to memory instead of a sound
 * device. It renders silence: it has no functions for songs, effects or speech.
 *
 * @note Provisional: everything except osqaudio_GetAbiVersion may still change without a new ABI version.
 *
 * Rules:
 *  - There is one instance for each process. Any thread may call, but only one at a time.
 *  - Every function except osqaudio_GetAbiVersion returns a value of enum osqaudio_result and gives its results through
 *    parameters.
 *  - The library mixes with the x87 at 24-bit precision, as the game does. A call that starts, mixes or stops sets that
 *    and restores the x87 control word of the caller; it clears the floating-point status flags.
 *  - Call osqaudio_Close before the DLL is unloaded: unloading alone does not free the memory of the library.
 */
#ifndef OSQAUDIO_H
#define OSQAUDIO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* OSQAUDIO_EXPORTS: building the DLL. OSQAUDIO_STATIC: the source is part of the program itself (tests). */
#if defined(OSQAUDIO_EXPORTS)
#define OSQAUDIO_EXPORT __declspec(dllexport)
#elif defined(OSQAUDIO_STATIC)
#define OSQAUDIO_EXPORT
#else
#define OSQAUDIO_EXPORT __declspec(dllimport)
#endif

/** @brief Version of the binary interface. */
#define OSQAUDIO_ABI_VERSION 1u

/** @brief Values of a frame: one for the left and one for the right channel. */
#define OSQAUDIO_CHANNELS 2

/** @brief Results of the functions. */
enum osqaudio_result
{
    OSQAUDIO_OK = 0,                 /**< Success. */
    OSQAUDIO_ERROR_ARGUMENT = 1,     /**< An argument is not allowed; nothing was done. */
    OSQAUDIO_ERROR_NOT_OPEN = 2,     /**< The library is not open. */
    OSQAUDIO_ERROR_ALREADY_OPEN = 3, /**< The library is open already and stays as it is. */
    OSQAUDIO_ERROR_START = 4,        /**< The library did not start (out of memory). It is not open. */
    OSQAUDIO_ERROR_RENDER = 5        /**< The library did not mix a whole block. */
};

/**
 * @brief Returns the version of the binary interface the DLL was built with.
 * @return OSQAUDIO_ABI_VERSION of the DLL. A program that was written for another version must not call the DLL.
 */
OSQAUDIO_EXPORT uint32_t __cdecl osqaudio_GetAbiVersion(void);

/**
 * @brief Starts the library.
 * @param frequency Output rate in Hz: 11025, 22050 or 44100, the rates of the game.
 * @param blockFrames Receives the length of a block in frames, the part the library mixes in one step (about 20 ms).
 *                    Written on success only.
 * @return OSQAUDIO_OK, OSQAUDIO_ERROR_ARGUMENT (another rate, blockFrames is NULL), OSQAUDIO_ERROR_ALREADY_OPEN or
 *         OSQAUDIO_ERROR_START.
 * @details The numbers of voices are those of the game: 20, at most 16 of them for songs and 7 for effects. The voices
 *          and the random state start with the same values every time.
 */
OSQAUDIO_EXPORT int32_t __cdecl osqaudio_Open(uint32_t frequency, uint32_t *blockFrames);

/**
 * @brief Mixes the next blocks.
 * @param samples Receives frameCount frames of OSQAUDIO_CHANNELS interleaved 16-bit values. May be NULL when
 *                frameCount is 0.
 * @param frameCount Number of frames, a multiple of the block length. 0 does nothing.
 * @return OSQAUDIO_OK, OSQAUDIO_ERROR_NOT_OPEN, OSQAUDIO_ERROR_ARGUMENT (samples is NULL, not a multiple of the block
 *         length) or OSQAUDIO_ERROR_RENDER (the content of samples is then undefined).
 * @details The sound does not depend on how the frames are divided into calls.
 */
OSQAUDIO_EXPORT int32_t __cdecl osqaudio_Render(int16_t *samples, uint32_t frameCount);

/**
 * @brief Stops the library and frees its memory. Does nothing when it is not open.
 * @return OSQAUDIO_OK.
 */
OSQAUDIO_EXPORT int32_t __cdecl osqaudio_Close(void);

#ifdef __cplusplus
}
#endif

#endif /* OSQAUDIO_H */
