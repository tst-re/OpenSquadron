/**
 * @file snd_test_render.c
 * @brief The sound library with an output to memory (see snd_test_render.h).
 */

#include <float.h>
#include <stdlib.h>
#include <string.h>

#include "snd/snd_output.h"
#include "snd_internal.h"

#include "snd_test_render.h"

/* Calls of the speech pump for a block: the game calls it every 10 ms, a block lasts 20 ms. */
#define TEST_PUMP_CALLS_PER_BLOCK 2

/* A stream ends within a few calls of the pump after it was closed. */
#define TEST_PUMP_CALLS_TO_STOP 100

const struct snd_test_settings snd_test_GameSettings = {
    .frequency = 22050,
    .maxChannels = 20,
    .maxMelodicVoices = 16,
    .maxStreamingVoices = 7,
    .flags = 1,
    .config = 0,
    .levelFlags = 0,
};

/* Output to memory: has room for one block at a time and keeps it. It mixes on the thread of the test, so it needs no
 * lock. */

static struct snd_test_output_state test_Output;
static bool test_ResetPrecision; /* the first block after a start sets the x87, as the mix thread of the game does */
static void (*test_Pump)(void);
static uint8_t test_Block[SND_TEST_MAX_BLOCK_FRAMES * SND_TEST_CHANNELS * sizeof(int16_t)];
static size_t test_BlockBytes; /* bytes mixed since the last call */
static bool test_Closing;      /* the buffer is being released */

static size_t test_ExpectedBlockBytes(void)
{
    return (size_t)snd_test_BlockFrames() * test_Output.channels * test_Output.bitsPerSample / 8;
}

static char __fastcall test_OutputReopen(unsigned int *frequency, uint8_t *stereo, uint8_t *bitsPerSample,
                                         int *bufferFrames, char *deviceName)
{
    test_Output.bufferOpen = true;
    test_Output.frequency = (int)*frequency;
    test_Output.channels = *stereo ? 2 : 1;
    test_Output.bitsPerSample = *bitsPerSample;
    test_ResetPrecision = true;
    *bufferFrames = SND_TEST_MAX_BLOCK_FRAMES;
    deviceName[0] = '\0';

    return 0;
}

static char __fastcall test_OutputOpen(void *window, unsigned int *frequency, uint8_t *stereo, uint8_t *bitsPerSample,
                                       int *bufferFrames, char *deviceName)
{
    (void)window;
    test_Output.deviceOpen = true;
    ++test_Output.openCalls;

    return test_OutputReopen(frequency, stereo, bitsPerSample, bufferFrames, deviceName);
}

static bool test_OutputReleaseBuffer(void)
{
    /* A timer that waited for the mixer lock comes in once more here. */
    test_Closing = true;
    snd_MixBufferFill_59756E();
    test_Closing = false;

    test_Output.bufferOpen = false;
    test_Output.playing = false;

    return true;
}

static bool test_OutputClose(void)
{
    test_Output.deviceOpen = false;

    return test_OutputReleaseBuffer();
}

static char __fastcall test_OutputLockBuffer(void **buffer, int *byteCount)
{
    if (test_Closing)
    {
        ++test_Output.lateLocks;
        return 0;
    }

    test_Output.playing = !snd_OutputPaused_6E1964;

    if (!test_Output.playing || test_ExpectedBlockBytes() > sizeof(test_Block))
    {
        return 0;
    }

    *buffer = test_Block;
    *byteCount = (int)test_ExpectedBlockBytes();

    return 1;
}

static char __fastcall test_OutputUnlockBuffer(unsigned long byteCount)
{
    test_BlockBytes += byteCount;
    return 1;
}

static char __fastcall test_OutputStartStreamPump(void (*pump)(void))
{
    test_Pump = pump;
    test_Output.pumpRunning = true;

    return 1;
}

static void __fastcall test_OutputStopStreamPump(void (*pump)(void))
{
    if (test_Pump == pump)
    {
        test_Pump = NULL;
        test_Output.pumpRunning = false;
    }
}

static const snd_output test_MemoryOutput = {
    .open = test_OutputOpen,
    .reopen = test_OutputReopen,
    .releaseBuffer = test_OutputReleaseBuffer,
    .close = test_OutputClose,
    .lockBuffer = test_OutputLockBuffer,
    .unlockBuffer = test_OutputUnlockBuffer,
    .startStreamPump = test_OutputStartStreamPump,
    .stopStreamPump = test_OutputStopStreamPump,
};

/* Start, blocks, stop */

/* x87 control word of the test before the mixer loads its own. */
static unsigned int test_SavedControlWord;

static void test_ResetRenderState(void)
{
    memset(snd_Voices_7D1F80, 0, sizeof(snd_Voices_7D1F80));
    snd_LcgState_63EC04 = 1;
}

bool snd_test_StartWithOutput(const snd_output *output, const struct snd_test_settings *settings)
{
    test_SavedControlWord = _control87(0, 0);
    test_ResetRenderState();
    snd_SetOutput(output);
    return snd_Initialize_593C34(settings->frequency, settings->maxChannels, (char)settings->maxMelodicVoices,
                                 (char)settings->maxStreamingVoices, (char)settings->flags, settings->config,
                                 (char)settings->levelFlags, 0) == 0;
}

bool snd_test_Start(const struct snd_test_settings *settings)
{
    return snd_test_StartWithOutput(&test_MemoryOutput, settings);
}

bool snd_test_Restart(const struct snd_test_settings *settings)
{
    snd_ShutdownKeepDevice_593D7B();
    test_ResetRenderState();
    return snd_Startup_593CC1((unsigned int)settings->frequency, settings->maxChannels,
                              (char)settings->maxMelodicVoices, (char)settings->maxStreamingVoices, settings->config,
                              (char)settings->levelFlags) == 0;
}

void snd_test_Stop(void)
{
    snd_ShutdownFull_593D46();

    /* The first block has set the precision of the mix thread; here that is the thread of the test. */
    _control87(test_SavedControlWord, _MCW_EM | _MCW_PC | _MCW_RC);
}

int snd_test_BlockFrames(void)
{
    return snd_TicksPerBuffer_7CCBCC;
}

static void test_RunPump(void)
{
    if (test_Pump != NULL)
    {
        test_Pump();
    }
}

const int16_t *snd_test_RenderBlock(void)
{
    int i;

    for (i = 0; i < TEST_PUMP_CALLS_PER_BLOCK; ++i)
    {
        test_RunPump();
    }

    test_BlockBytes = 0;

    if (test_Output.bufferOpen)
    {
        if (test_ResetPrecision)
        {
            snd_ResetFPU_5977CC();
            test_ResetPrecision = false;
        }

        snd_MixBufferFill_59756E();
    }

    if (test_BlockBytes == 0 || test_BlockBytes != test_ExpectedBlockBytes())
    {
        return NULL;
    }

    return (const int16_t *)test_Block;
}

bool snd_test_StartSpeech(void *bank)
{
    snd_StreamInit_59DAAF();
    return snd_StreamCacheFormat_59DA6A(bank, 0);
}

static bool test_AnyStreamActive(void)
{
    int slot;

    for (slot = 0; slot < 8; ++slot)
    {
        if (snd_StreamSlots_6E1BA8[slot].state != 0)
        {
            return true;
        }
    }

    return false;
}

bool snd_test_StopSpeech(void)
{
    int slot;
    int calls;

    for (slot = 0; slot < 8; ++slot)
    {
        if (snd_StreamSlots_6E1BA8[slot].state != 0)
        {
            snd_StreamCodecClose_59D3FA(snd_StreamSlots_6E1BA8[slot].streamHandle);
        }
    }

    for (calls = 0; calls < TEST_PUMP_CALLS_TO_STOP && test_AnyStreamActive(); ++calls)
    {
        test_RunPump();
    }

    if (test_AnyStreamActive())
    {
        return false;
    }

    snd_StreamShutdown_59DB7C();

    return true;
}

bool snd_test_AnyVoiceActive(void)
{
    int channel;

    for (channel = 0; channel < snd_MaxChannels_7DA3A0; ++channel)
    {
        if (snd_ChanIface_IsActive_598587((uint8_t)channel))
        {
            return true;
        }
    }

    return false;
}

struct snd_test_output_state snd_test_GetOutputState(void)
{
    return test_Output;
}
