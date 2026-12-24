/**
 * @file osqaudio.c
 * @brief Exports of osqaudio.dll (see osqaudio.h) and the output to memory they mix with.
 */

#include <float.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "snd/snd.h"
#include "snd/snd_mixdsp.h"
#include "snd/snd_output.h"
#include "snd/snd_vm.h"

#include "osqaudio.h"

/* The sound settings the game starts with. */
#define OSQAUDIO_MAX_VOICES 20
#define OSQAUDIO_MAX_SONG_VOICES 16
#define OSQAUDIO_MAX_EFFECT_VOICES 7

#define OSQAUDIO_FRAME_BYTES (OSQAUDIO_CHANNELS * sizeof(int16_t))

/* Output to memory: osqaudio_Render gives it room for one block and lets the library mix. It runs on the thread of the
 * caller, so it needs no lock. */

static int16_t *osqaudio_BlockTarget; /* room for the next block; NULL = none */
static size_t osqaudio_MixedBytes;    /* bytes mixed into it */

static size_t osqaudio_BlockBytes(void)
{
    return (size_t)snd_TicksPerBuffer_7CCBCC * OSQAUDIO_FRAME_BYTES;
}

static char __fastcall osqaudio_OutputReopen(unsigned int *frequency, uint8_t *stereo, uint8_t *bitsPerSample,
                                             int *bufferFrames, char *deviceName)
{
    /* The library asks for 16-bit stereo; that and the rate stay as they are. */
    (void)frequency;
    (void)stereo;
    (void)bitsPerSample;
    *bufferFrames = 0; /* the buffer belongs to the caller; the mixer does not use its length */
    deviceName[0] = '\0';

    return 0;
}

static char __fastcall osqaudio_OutputOpen(void *window, unsigned int *frequency, uint8_t *stereo,
                                           uint8_t *bitsPerSample, int *bufferFrames, char *deviceName)
{
    (void)window;

    return osqaudio_OutputReopen(frequency, stereo, bitsPerSample, bufferFrames, deviceName);
}

static bool osqaudio_OutputClose(void)
{
    return true;
}

static char __fastcall osqaudio_OutputLockBuffer(void **buffer, int *byteCount)
{
    if (osqaudio_BlockTarget == NULL)
    {
        return 0;
    }

    *buffer = osqaudio_BlockTarget;
    *byteCount = (int)osqaudio_BlockBytes();

    return 1;
}

static char __fastcall osqaudio_OutputUnlockBuffer(unsigned long byteCount)
{
    osqaudio_MixedBytes = byteCount;
    osqaudio_BlockTarget = NULL;

    return 1;
}

/* No export starts speech, so there is no pump to call. */
static char __fastcall osqaudio_OutputStartStreamPump(void (*pump)(void))
{
    (void)pump;

    return 0;
}

static void __fastcall osqaudio_OutputStopStreamPump(void (*pump)(void))
{
    (void)pump;
}

static const snd_output osqaudio_MemoryOutput = {
    .open = osqaudio_OutputOpen,
    .reopen = osqaudio_OutputReopen,
    .releaseBuffer = osqaudio_OutputClose,
    .close = osqaudio_OutputClose,
    .lockBuffer = osqaudio_OutputLockBuffer,
    .unlockBuffer = osqaudio_OutputUnlockBuffer,
    .startStreamPump = osqaudio_OutputStartStreamPump,
    .stopStreamPump = osqaudio_OutputStopStreamPump,
};

/* x87 */

/* Sets the precision of the mixer; returns the control word of the caller for osqaudio_RestorePrecision. */
static unsigned int osqaudio_SetMixerPrecision(void)
{
    unsigned int controlWord;

    __control87_2(0, 0, &controlWord, NULL);
    snd_ResetFPU_5977CC();

    return controlWord;
}

static void osqaudio_RestorePrecision(unsigned int controlWord)
{
    unsigned int current;

    /* A flag left by the mixer would raise its exception in a caller that does not mask it. */
    _clearfp();
    __control87_2(controlWord, _MCW_EM | _MCW_PC | _MCW_RC | _MCW_IC, &current, NULL);
}

/* Exports */

uint32_t __cdecl osqaudio_GetAbiVersion(void)
{
    return OSQAUDIO_ABI_VERSION;
}

int32_t __cdecl osqaudio_Open(uint32_t frequency, uint32_t *blockFrames)
{
    unsigned int controlWord;
    int status;

    if (snd_IsInitialized_593DB0())
    {
        return OSQAUDIO_ERROR_ALREADY_OPEN;
    }

    if (blockFrames == NULL || (frequency != 11025 && frequency != 22050 && frequency != 44100))
    {
        return OSQAUDIO_ERROR_ARGUMENT;
    }

    /* The start of the library resets only some fields of the voices and leaves the random state as it is. */
    memset(snd_Voices_7D1F80, 0, sizeof(snd_Voices_7D1F80));
    snd_LcgState_63EC04 = 1;

    controlWord = osqaudio_SetMixerPrecision();
    snd_SetOutput(&osqaudio_MemoryOutput);
    status = snd_Initialize_593C34((int)frequency, OSQAUDIO_MAX_VOICES, OSQAUDIO_MAX_SONG_VOICES,
                                   OSQAUDIO_MAX_EFFECT_VOICES, 1, 0, 0, 0);
    osqaudio_RestorePrecision(controlWord);

    if (status != 0)
    {
        return OSQAUDIO_ERROR_START;
    }

    *blockFrames = (uint32_t)snd_TicksPerBuffer_7CCBCC;

    return OSQAUDIO_OK;
}

int32_t __cdecl osqaudio_Render(int16_t *samples, uint32_t frameCount)
{
    int32_t result = OSQAUDIO_OK;
    unsigned int controlWord;
    uint32_t blockFrames;

    if (!snd_IsInitialized_593DB0())
    {
        return OSQAUDIO_ERROR_NOT_OPEN;
    }

    blockFrames = (uint32_t)snd_TicksPerBuffer_7CCBCC;

    if ((samples == NULL && frameCount != 0) || frameCount % blockFrames != 0)
    {
        return OSQAUDIO_ERROR_ARGUMENT;
    }

    controlWord = osqaudio_SetMixerPrecision();

    while (frameCount != 0 && result == OSQAUDIO_OK)
    {
        osqaudio_BlockTarget = samples;
        osqaudio_MixedBytes = 0;
        snd_MixBufferFill_59756E();
        osqaudio_BlockTarget = NULL;

        if (osqaudio_MixedBytes != osqaudio_BlockBytes())
        {
            result = OSQAUDIO_ERROR_RENDER;
        }

        samples += (size_t)blockFrames * OSQAUDIO_CHANNELS;
        frameCount -= blockFrames;
    }

    osqaudio_RestorePrecision(controlWord);

    return result;
}

int32_t __cdecl osqaudio_Close(void)
{
    unsigned int controlWord = osqaudio_SetMixerPrecision();

    /* Does nothing when the library is not started. */
    snd_ShutdownFull_593D46();
    osqaudio_RestorePrecision(controlWord);

    return OSQAUDIO_OK;
}
