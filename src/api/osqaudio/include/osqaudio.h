/**
 * @file osqaudio.h
 * @brief C interface of osqaudio.dll, the sound library of the game for external tools.
 *
 * The DLL holds the sound library the game links (src/libs/engine/audio/snd) and mixes to memory instead of a sound
 * device. It plays the songs, sound effects and speech recordings of the game's files, one sound at a time. The
 * contract with examples is in docs/api/osqaudio.md.
 *
 * Rules:
 *  - There is one instance for each process. Any thread may call, but only one at a time.
 *  - Every function except osqaudio_GetAbiVersion returns a value of enum osqaudio_result and gives its results through
 *    parameters. Unless its description says otherwise, a function writes them on success only.
 *  - The DLL copies the files it is given. The caller may change or free its memory after the call.
 *  - Files are checked before use. A parameter named problem receives a text that says what is wrong with a refused
 *    file, NULL in all other cases. The parameter may be NULL. The text is English, stays valid until the DLL is
 *    unloaded, and may differ in another version.
 *  - Every start of a sound begins from the same state, so equal calls give equal sound, whatever played before.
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

/** @brief Version of the binary interface. A change that an existing program would notice gets a new one. */
#define OSQAUDIO_ABI_VERSION 2u

/** @brief Values of a frame: one for the left and one for the right channel. */
#define OSQAUDIO_CHANNELS 2

/** @brief Volume or pan of osqaudio_StartEffect: the value of the effect table. */
#define OSQAUDIO_DEFAULT 255u

/** @brief Results of the functions. */
enum osqaudio_result
{
    OSQAUDIO_OK = 0,                 /**< Success. */
    OSQAUDIO_ERROR_ARGUMENT = 1,     /**< An argument is not allowed. */
    OSQAUDIO_ERROR_NOT_OPEN = 2,     /**< The library is not open. */
    OSQAUDIO_ERROR_ALREADY_OPEN = 3, /**< The library is open already and stays as it is. */
    OSQAUDIO_ERROR_START = 4,        /**< The library did not start (out of memory). It is closed. */
    OSQAUDIO_ERROR_RENDER = 5,       /**< The library did not mix a whole block. */
    OSQAUDIO_ERROR_MEMORY = 6,       /**< No memory for a copy of a file or for a speech stream. */
    OSQAUDIO_ERROR_NOT_LOADED = 7,   /**< The files the sound needs are not loaded. */
    OSQAUDIO_ERROR_NOT_FOUND = 8,    /**< The files hold no such sound. */
    OSQAUDIO_ERROR_PROJ = 9,         /**< proj_SND is refused. */
    OSQAUDIO_ERROR_POOL = 10,        /**< pool_SND is refused. */
    OSQAUDIO_ERROR_SAMPLES = 11,     /**< sdir_SND is refused, or does not fit samp_SND. */
    OSQAUDIO_ERROR_SONG = 12,        /**< The song is refused. */
    OSQAUDIO_ERROR_SPEECH = 13       /**< The speech bank is refused. */
};

/** @brief States of the sound. */
enum osqaudio_state
{
    OSQAUDIO_STATE_STOPPED = 0, /**< Nothing sounds. */
    OSQAUDIO_STATE_PLAYING = 1, /**< The song, effect or recording plays. */
    OSQAUDIO_STATE_DECAYING = 2 /**< It has ended or was stopped, and what is left of it fades out. */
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
 * @details The numbers of voices are those of the game: 20, at most 16 of them for songs and 7 for effects.
 */
OSQAUDIO_EXPORT int32_t __cdecl osqaudio_Open(uint32_t frequency, uint32_t *blockFrames);

/**
 * @brief Loads the audio groups: the instruments of the songs and the sound effects (docs/formats/snd.md).
 * @param proj Content of proj_SND.
 * @param projSize Its size in bytes, at least 1, as all sizes.
 * @param pool Content of pool_SND.
 * @param poolSize Its size in bytes.
 * @param sdir Content of sdir_SND.
 * @param sdirSize Its size in bytes.
 * @param samp Content of samp_SND, as in the file: the DLL adds the bytes the mixer reads behind it.
 * @param sampSize Its size in bytes.
 * @param problem Receives the problem of a refused file, else NULL. May be NULL.
 * @return OSQAUDIO_OK, OSQAUDIO_ERROR_NOT_OPEN, OSQAUDIO_ERROR_ARGUMENT (a pointer other than problem is NULL, a size
 *         is 0), OSQAUDIO_ERROR_MEMORY, OSQAUDIO_ERROR_PROJ, OSQAUDIO_ERROR_POOL, OSQAUDIO_ERROR_SAMPLES or
 *         OSQAUDIO_ERROR_START.
 * @details On success the files replace those of an earlier call, and the sound that plays ends. After an error other
 *          than OSQAUDIO_ERROR_START everything is as before. The files stay loaded until osqaudio_Close.
 */
OSQAUDIO_EXPORT int32_t __cdecl osqaudio_LoadGroups(const void *proj, uint32_t projSize, const void *pool,
                                                    uint32_t poolSize, const void *sdir, uint32_t sdirSize,
                                                    const void *samp, uint32_t sampSize, const char **problem);

/**
 * @brief Loads the speech bank, the file "speech" (docs/formats/speech.md).
 * @param bank Content of the file.
 * @param size Its size in bytes, at least 1.
 * @param entryCount Receives the number of recordings.
 * @param problem Receives the problem of a refused file, else NULL. May be NULL.
 * @return OSQAUDIO_OK, OSQAUDIO_ERROR_NOT_OPEN, OSQAUDIO_ERROR_ARGUMENT (bank or entryCount is NULL, size is 0),
 *         OSQAUDIO_ERROR_MEMORY, OSQAUDIO_ERROR_SPEECH or OSQAUDIO_ERROR_START.
 * @details As osqaudio_LoadGroups: it replaces the bank and ends the sound on success, and changes nothing on an error
 *          other than OSQAUDIO_ERROR_START.
 */
OSQAUDIO_EXPORT int32_t __cdecl osqaudio_LoadSpeech(const void *bank, uint32_t size, uint32_t *entryCount,
                                                    const char **problem);

/**
 * @brief Ends the sound that plays and starts a song at full volume.
 * @param groupId Id of the song group in proj_SND.
 * @param songId Id of the song record in that group.
 * @param song Content of the song file (docs/formats/sng.md).
 * @param size Its size in bytes, at least 1.
 * @param loop 0 = the song ends where it would loop; else it loops, as in the game. A song without a loop always ends.
 * @param problem Receives the problem of a refused song, else NULL. May be NULL.
 * @return OSQAUDIO_OK, OSQAUDIO_ERROR_NOT_OPEN, OSQAUDIO_ERROR_ARGUMENT (song is NULL, size is 0),
 *         OSQAUDIO_ERROR_NOT_LOADED (no groups), OSQAUDIO_ERROR_MEMORY, OSQAUDIO_ERROR_SONG, OSQAUDIO_ERROR_NOT_FOUND
 *         (no such song group or record) or OSQAUDIO_ERROR_START.
 * @details After an error nothing plays.
 */
OSQAUDIO_EXPORT int32_t __cdecl osqaudio_StartSong(uint32_t groupId, uint32_t songId, const void *song, uint32_t size,
                                                   uint32_t loop, const char **problem);

/**
 * @brief Ends the sound that plays and starts a sound effect.
 * @param groupId Id of the effect group in proj_SND.
 * @param effectId Id of the effect in that group.
 * @param volume Volume, 0 to 127, or OSQAUDIO_DEFAULT.
 * @param pan Pan, 0 (left) to 127 (right), 64 = center, or OSQAUDIO_DEFAULT.
 * @return OSQAUDIO_OK, OSQAUDIO_ERROR_NOT_OPEN, OSQAUDIO_ERROR_ARGUMENT (another volume or pan),
 *         OSQAUDIO_ERROR_NOT_LOADED (no groups), OSQAUDIO_ERROR_NOT_FOUND (no such group or effect, or the files lack
 *         what it plays) or OSQAUDIO_ERROR_START.
 * @details Many effects play until osqaudio_Stop. The DLL cannot tell them from long ones: limit the time you render.
 *          After an error nothing plays.
 */
OSQAUDIO_EXPORT int32_t __cdecl osqaudio_StartEffect(uint32_t groupId, uint32_t effectId, uint32_t volume,
                                                     uint32_t pan);

/**
 * @brief Ends the sound that plays and starts a speech recording at full volume.
 * @param index Index of the recording, less than the number osqaudio_LoadSpeech gave.
 * @return OSQAUDIO_OK, OSQAUDIO_ERROR_NOT_OPEN, OSQAUDIO_ERROR_NOT_LOADED (no speech bank), OSQAUDIO_ERROR_NOT_FOUND,
 *         OSQAUDIO_ERROR_MEMORY or OSQAUDIO_ERROR_START.
 * @details The recording begins after a short silence, while the library fills its buffer. After an error nothing
 *          plays.
 */
OSQAUDIO_EXPORT int32_t __cdecl osqaudio_StartSpeech(uint32_t index);

/**
 * @brief Ends the sound as the game does; when it is ending already, cuts it off.
 * @return OSQAUDIO_OK or OSQAUDIO_ERROR_NOT_OPEN.
 * @details In the state OSQAUDIO_STATE_PLAYING a song stops, an effect gets its key-off, and a recording ends. The
 *          state is then OSQAUDIO_STATE_DECAYING, or OSQAUDIO_STATE_STOPPED when nothing has sounded yet: render on to
 *          hear the rest. In the state OSQAUDIO_STATE_DECAYING another call fades out the voices of a song or effect
 *          within 17 ms; a recording ends within about 60 ms on its own. Does nothing when nothing sounds.
 */
OSQAUDIO_EXPORT int32_t __cdecl osqaudio_Stop(void);

/**
 * @brief Gives the state of the sound after the last block that was mixed.
 * @param state Receives a value of enum osqaudio_state.
 * @param loopCount Receives how often the song has looped, modulo 65536. Keeps its value until the next start or
 *                  load; 0 for effects and recordings. May be NULL.
 * @return OSQAUDIO_OK, OSQAUDIO_ERROR_NOT_OPEN or OSQAUDIO_ERROR_ARGUMENT (state is NULL).
 */
OSQAUDIO_EXPORT int32_t __cdecl osqaudio_GetStatus(uint32_t *state, uint32_t *loopCount);

/**
 * @brief Mixes the next blocks.
 * @param samples Receives frameCount frames of OSQAUDIO_CHANNELS interleaved 16-bit values. May be NULL when
 *                frameCount is 0.
 * @param frameCount Number of frames, a multiple of the block length. 0 does nothing.
 * @return OSQAUDIO_OK, OSQAUDIO_ERROR_NOT_OPEN, OSQAUDIO_ERROR_ARGUMENT (samples is NULL, not a multiple of the block
 *         length) or OSQAUDIO_ERROR_RENDER (the content of samples is then undefined).
 * @details The sound does not depend on how the frames are divided into calls. Without a sound the blocks are silent,
 *          but a small constant offset can remain after one has ended, until the next start (docs/api/osqaudio.md).
 *          To find the end of a sound, mix one block at a time and call osqaudio_GetStatus after each.
 */
OSQAUDIO_EXPORT int32_t __cdecl osqaudio_Render(int16_t *samples, uint32_t frameCount);

/**
 * @brief Stops the library and frees its memory with all loaded files. Does nothing when it is not open.
 * @return OSQAUDIO_OK.
 */
OSQAUDIO_EXPORT int32_t __cdecl osqaudio_Close(void);

#ifdef __cplusplus
}
#endif

#endif /* OSQAUDIO_H */
