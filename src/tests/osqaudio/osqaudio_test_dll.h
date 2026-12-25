#pragma once

/**
 * @file osqaudio_test_dll.h
 * @brief Loads osqaudio.dll the way a tool does: at run time, with its functions found by name.
 */

#include <stdbool.h>
#include <stdint.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/** @brief The loaded DLL and its functions (osqaudio.h). stopSound is osqaudio_Stop: cmocka has a macro named stop. */
struct test_osqaudio_dll
{
    HMODULE module;
    uint32_t(__cdecl *getAbiVersion)(void);
    int32_t(__cdecl *open)(uint32_t frequency, uint32_t *blockFrames);
    int32_t(__cdecl *loadGroups)(const void *proj, uint32_t projSize, const void *pool, uint32_t poolSize,
                                 const void *sdir, uint32_t sdirSize, const void *samp, uint32_t sampSize,
                                 const char **problem);
    int32_t(__cdecl *loadSpeech)(const void *bank, uint32_t size, uint32_t *entryCount, const char **problem);
    int32_t(__cdecl *startSong)(uint32_t groupId, uint32_t songId, const void *song, uint32_t size, uint32_t loop,
                                const char **problem);
    int32_t(__cdecl *startEffect)(uint32_t groupId, uint32_t effectId, uint32_t volume, uint32_t pan);
    int32_t(__cdecl *startSpeech)(uint32_t index);
    int32_t(__cdecl *stopSound)(void);
    int32_t(__cdecl *getStatus)(uint32_t *state, uint32_t *loopCount);
    int32_t(__cdecl *render)(int16_t *samples, uint32_t frameCount);
    int32_t(__cdecl *close)(void);
};

/**
 * @brief Loads the DLL from the folder above the test programs.
 * @param dll Receives the module and the functions; module is NULL when the DLL does not load.
 * @return true when the DLL has loaded and has all functions.
 */
bool test_osqaudio_Load(struct test_osqaudio_dll *dll);

/**
 * @brief Unloads the DLL.
 * @param dll The DLL; module is NULL afterwards.
 * @return true on success.
 */
bool test_osqaudio_Free(struct test_osqaudio_dll *dll);
