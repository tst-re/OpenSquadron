/**
 * @file snd_output.c
 * @brief Link between the mixer and its output: opens, reopens and closes the output, sets the mixer up for its
 *        format and runs the mix loop.
 *
 * The output itself (the sound device, the timer or thread that calls snd_MixBufferFill_59756E) is behind the table of
 * snd_output.h.
 */

#include <stdint.h>
#include <string.h>

#include "snd/snd_output.h"

#include "snd_internal.h"

/* Result of a start without an output, as when no sound device opens. */
#define SND_ERROR_NO_OUTPUT 1

/* Driver version string (copied into snd_DriverVersion_7DE806). */
static const char DIRECTSOUND_V2_0_NOV_10_1998_63F4EC[] = "DirectSound, V2.0 (Nov 10 1998)";

const snd_output *snd_Output;

HANDLE snd_MixSemaphore_6E195C;

static unsigned int snd_FPUControlWord_6E1960;

char snd_OutputPaused_6E1964;

static unsigned int snd_BytesPerFrame_6E1968;

static unsigned int snd_FramesMixed_6E1974;

static char snd_MixerInitialized_6E19A0;

/* Performance counters of the original (written, never read). */
static DWORD snd_LastPerfCounter_6E19AC;

static unsigned int snd_PeakSamples_7C1D60;

static int snd_PerfMix_7C1D64;

static int snd_PerfEffects_7C2634;

static unsigned int snd_PerfBufferSamples_7C2638;

static int snd_PerfPostProcess_7C263C;

static int snd_PerfFrameDelta_7C3B74;

static int snd_PerfUpdate_7C3B78;

/* Voices of the x87 mixer, which is not ported. The array is only passed to
 * snd_AllocMixer_59AA30 and snd_WriteMixOutput_59A230, as in the original. */
snd_MixerContext snd_MixerContext_7C2640[64];

/* Active output format, set by snd_ConfigureMixer_59838A. */
static uint8_t snd_ActiveStereo_7DE704;

static uint8_t snd_ActiveBitsPerSample_7DE705;

static char snd_DeviceName_7DE706[256];

static char snd_DriverVersion_7DE806[258];

void snd_SetOutput(const snd_output *output)
{
    snd_Output = output;
}

void snd_MixBufferFill_59756E(void)
{
    unsigned int frameOffset;
    LARGE_INTEGER perfStart;
    LARGE_INTEGER perfEnd;
    int outBytes;
    LARGE_INTEGER perfMid;
    unsigned int framesLeft;
    void *outBuf;

    snd_PerfPostProcess_7C263C = 0;
    snd_PerfEffects_7C2634 = 0;
    snd_PerfMix_7C1D64 = 0;
    QueryPerformanceCounter(&perfStart);

    if (snd_LastPerfCounter_6E19AC)
    {
        snd_PerfFrameDelta_7C3B74 = (int)(perfStart.LowPart - snd_LastPerfCounter_6E19AC);
    }
    else
    {
        snd_PerfFrameDelta_7C3B74 = 0;
    }

    snd_LastPerfCounter_6E19AC = perfStart.LowPart;

    if (snd_MixerInitialized_6E19A0 && snd_Initialized_6E1940)
    {
        QueryPerformanceCounter(&perfStart);
        snd_UpdateSources_58B1A1();
        QueryPerformanceCounter(&perfMid);
        snd_PerfUpdate_7C3B78 = (int)(perfMid.LowPart - perfStart.LowPart);

        if (snd_Output->lockBuffer(&outBuf, &outBytes))
        {
            framesLeft = (unsigned int)outBytes / snd_BytesPerFrame_6E1968 + snd_TicksPerBuffer_7CCBCC - 1;
            snd_PerfBufferSamples_7C2638 = framesLeft - framesLeft % (unsigned int)snd_TicksPerBuffer_7CCBCC;

            if (snd_PerfBufferSamples_7C2638 > snd_PeakSamples_7C1D60)
            {
                snd_PeakSamples_7C1D60 = snd_PerfBufferSamples_7C2638;
            }

            frameOffset = 0;

            while (framesLeft >= (unsigned int)snd_TicksPerBuffer_7CCBCC)
            {
                snd_StreamRingsPreMix_599FBB();
                QueryPerformanceCounter(&perfStart);
                snd_MixChannels_5953E5();
                QueryPerformanceCounter(&perfMid);
                snd_SynthTick_591484();
                QueryPerformanceCounter(&perfEnd);
                snd_PerfMix_7C1D64 += (int)(perfMid.LowPart - perfStart.LowPart);
                snd_PerfEffects_7C2634 += (int)(perfEnd.LowPart - perfMid.LowPart);

                snd_WriteMixOutput_59A230((int)(intptr_t)snd_MixerContext_7C2640, snd_TicksPerBuffer_7CCBCC,
                                          (int16_t *)((char *)outBuf + snd_BytesPerFrame_6E1968 * frameOffset));
                frameOffset += snd_TicksPerBuffer_7CCBCC;
                snd_FramesMixed_6E1974 += snd_TicksPerBuffer_7CCBCC;
                framesLeft -= snd_TicksPerBuffer_7CCBCC;

                QueryPerformanceCounter(&perfStart);
                snd_StreamRingsPostMix_599DF6();
                QueryPerformanceCounter(&perfMid);
                snd_PerfPostProcess_7C263C += (int)(perfMid.LowPart - perfStart.LowPart);
            }

            snd_Output->unlockBuffer(snd_BytesPerFrame_6E1968 * frameOffset);
        }
    }
}

void snd_ResetFPU_5977CC(void)
{
    __asm
        {
        finit
        fstcw word ptr snd_FPUControlWord_6E1960
        }
    snd_FPUControlWord_6E1960 &= 0xFFFFFCFF;
    __asm { fldcw word ptr snd_FPUControlWord_6E1960 }
}

/** @brief Makes the mixer lock and clears the pause. The output may start to mix as soon as it opens. */
static void snd_PrepareOutput(void)
{
    /* Port change: one semaphore as long as the output is open. The original makes a new one for every changed setting
     * and never closes the one before. */
    if (snd_MixSemaphore_6E195C == NULL)
    {
        snd_MixSemaphore_6E195C = CreateSemaphoreA(0, 1, 1, 0);
    }

    /* Port change: the original clears the pause when it sets up the mix timer. Here an output only reads the flag. */
    snd_OutputPaused_6E1964 = 0;
}

static void snd_CloseMixSemaphore(void)
{
    CloseHandle(snd_MixSemaphore_6E195C);
    snd_MixSemaphore_6E195C = NULL;
}

int __fastcall snd_CreateDevice_598314(HWND hwnd, unsigned int *frequency, uint16_t maxChannels, char flags, int config,
                                       char levelFlags)
{
    uint8_t retCode;
    uint8_t bitsPerSample;
    uint8_t stereo;
    int bufferSamples;

    /* Guard: no output is set. */
    if (snd_Output == NULL)
    {
        return SND_ERROR_NO_OUTPUT;
    }

    bitsPerSample = 16;
    stereo = 1;
    snd_PrepareOutput();
    retCode =
        (uint8_t)snd_Output->open(hwnd, frequency, &stereo, &bitsPerSample, &bufferSamples, snd_DeviceName_7DE706);

    if (!retCode)
    {
        return (uint8_t)snd_ConfigureMixer_59838A(*frequency, (char)stereo, bitsPerSample, bufferSamples, maxChannels,
                                                  flags, config, levelFlags);
    }

    snd_CloseMixSemaphore();

    return retCode;
}

char __fastcall snd_ConfigureMixer_59838A(unsigned int frequency, char stereo, uint8_t bitsPerSample, int bufferSamples,
                                          uint16_t maxChannels, char flags, int config, char levelFlags)
{
    unsigned int ticksPerBuffer;
    unsigned int bytesPerFrame;
    char retCode;

    ticksPerBuffer = (frequency / 0x32u) & ~0xFu;
    snd_TicksPerBuffer_7CCBCC = (int)ticksPerBuffer;

    if (bitsPerSample == 16)
    {
        retCode = snd_AllocMixer_59AA30(snd_MixerContext_7C2640, maxChannels, frequency, 17, flags, bufferSamples,
                                        config, levelFlags);
    }
    else
    {
        retCode = snd_AllocMixer_59AA30(snd_MixerContext_7C2640, maxChannels, frequency, 8, flags, bufferSamples,
                                        config, levelFlags);
    }

    if (!retCode)
    {
        snd_Frequency_7DE700 = (int)frequency;
        snd_ActiveBitsPerSample_7DE705 = bitsPerSample;
        snd_ActiveStereo_7DE704 = (uint8_t)stereo;
        strcpy(snd_DriverVersion_7DE806, DIRECTSOUND_V2_0_NOV_10_1998_63F4EC);

        if (stereo)
        {
            bytesPerFrame = (unsigned int)((int)bitsPerSample >> 2);
        }
        else
        {
            bytesPerFrame = (unsigned int)((int)bitsPerSample >> 3);
        }

        snd_BytesPerFrame_6E1968 = bytesPerFrame;
        snd_FramesMixed_6E1974 = 0;
        snd_MixerInitialized_6E19A0 = 1;
    }

    return retCode;
}

int __fastcall snd_InitDriver_598499(unsigned int *frequency, uint16_t maxChannels, int config, char levelFlags)
{
    uint8_t retCode;
    uint8_t bitsPerSample;
    uint8_t stereo;
    int bufferSamples;

    /* Guard: no output is set. */
    if (snd_Output == NULL)
    {
        return SND_ERROR_NO_OUTPUT;
    }

    bitsPerSample = 16;
    stereo = 1;
    snd_PrepareOutput();
    retCode = (uint8_t)snd_Output->reopen(frequency, &stereo, &bitsPerSample, &bufferSamples, snd_DeviceName_7DE706);

    if (!retCode)
    {
        return (uint8_t)snd_ConfigureMixer_59838A(*frequency, (char)stereo, bitsPerSample, bufferSamples, maxChannels,
                                                  1, config, levelFlags);
    }

    return retCode;
}

void snd_FullShutdown_59850B(void)
{
    snd_MixerInitialized_6E19A0 = 0;
    snd_Output->close();
    snd_CloseMixSemaphore();
    snd_FreeMixer_59AAE9();
}

void snd_LightShutdown_598521(void)
{
    /* Guard: a timer callback that waits for the mixer lock during the release must not mix into the released buffer. */
    snd_MixerInitialized_6E19A0 = 0;
    snd_Output->releaseBuffer();
    snd_FreeMixer_59AAE9();
}
