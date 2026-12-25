/**
 * @file osqaudio.c
 * @brief Exports of osqaudio.dll (see osqaudio.h) and the output to memory they mix with.
 */

#include <float.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "snd/snd.h"
#include "snd/snd_check.h"
#include "snd/snd_mixdsp.h"
#include "snd/snd_output.h"
#include "snd/snd_registry.h"
#include "snd/snd_songpage.h"
#include "snd/snd_stream.h"
#include "snd/snd_vm.h"

#include "osqaudio.h"

/* The sound settings the game starts with. */
#define OSQAUDIO_MAX_VOICES 20
#define OSQAUDIO_MAX_SONG_VOICES 16
#define OSQAUDIO_MAX_EFFECT_VOICES 7

#define OSQAUDIO_MAX_VOLUME 127

/* Volume group of the effects. */
#define OSQAUDIO_EFFECT_VOLUME_GROUP 31

#define OSQAUDIO_MAX_ID 0xFFFFu

/* Result of the library for a song that did not start. */
#define OSQAUDIO_NO_SONG 0xFFFFFFFFu

/* Bytes the library may read from the start of a speech stream. */
#define OSQAUDIO_SPEECH_PADDING 1024u

/* The game calls the speech pump every 10 ms, a block lasts about 20 ms. */
#define OSQAUDIO_PUMP_CALLS_PER_BLOCK 2

#define OSQAUDIO_FRAME_BYTES (OSQAUDIO_CHANNELS * sizeof(int16_t))

/* Output to memory: osqaudio_Render gives it room for one block and lets the library mix. It runs on the thread of the
 * caller, so it needs no lock. */

static int16_t *osqaudio_BlockTarget; /* room for the next block; NULL = none */
static size_t osqaudio_MixedBytes;    /* bytes mixed into it */
static void (*osqaudio_Pump)(void);   /* speech pump; NULL = no speech */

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

static char __fastcall osqaudio_OutputStartStreamPump(void (*pump)(void))
{
    osqaudio_Pump = pump;

    return 1;
}

static void __fastcall osqaudio_OutputStopStreamPump(void (*pump)(void))
{
    (void)pump;
    osqaudio_Pump = NULL;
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

/* Loaded files: copies of what the caller passed. */

struct osqaudio_groups
{
    uint8_t *proj;
    uint8_t *pool;
    uint8_t *sdir;
    uint8_t *samp;
};

static struct osqaudio_groups osqaudio_Groups; /* proj is NULL when no groups are loaded */
static uint8_t *osqaudio_SpeechBank;
static uint32_t osqaudio_SpeechCount;
static uint8_t *osqaudio_Song; /* file of the song that plays */

/* Copies a file and puts bytes of 0 behind it. NULL = no memory. */
static uint8_t *osqaudio_CopyFile(const void *data, uint32_t size, uint32_t padding)
{
    uint8_t *copy;

    if (size > UINT32_MAX - padding)
    {
        return NULL;
    }

    copy = malloc((size_t)size + padding);

    if (copy != NULL)
    {
        memcpy(copy, data, size);
        memset(copy + size, 0, padding);
    }

    return copy;
}

static void osqaudio_FreeGroups(struct osqaudio_groups *groups)
{
    free(groups->proj);
    free(groups->pool);
    free(groups->sdir);
    free(groups->samp);
    memset(groups, 0, sizeof(*groups));
}

static void osqaudio_SetProblem(const char **problem, const char *text)
{
    if (problem != NULL)
    {
        *problem = text;
    }
}

/* The sound that plays */

enum osqaudio_kind
{
    OSQAUDIO_KIND_NONE,
    OSQAUDIO_KIND_SONG,
    OSQAUDIO_KIND_EFFECT,
    OSQAUDIO_KIND_SPEECH
};

static enum osqaudio_kind osqaudio_Kind;
static unsigned int osqaudio_Handle; /* song page or voice */
static void *osqaudio_Stream;        /* speech stream */
static bool osqaudio_StopCalled;
static uint32_t osqaudio_LoopCount;

static uint32_t osqaudio_Frequency;

/* Starts the library in the same state every time. */
static bool osqaudio_StartLibrary(void)
{
    /* The start of the library resets only some fields of the voices, the volume groups and the song pages. It leaves
     * the random state and the effects of the groups that were registered before as they are. */
    memset(snd_Voices_7D1F80, 0, sizeof(snd_Voices_7D1F80));
    memset(snd_CcRamps_7D7E80, 0, sizeof(snd_CcRamps_7D7E80));
    memset(snd_SongPagePool_7C3BE0, 0, sizeof(snd_SongPagePool_7C3BE0));
    snd_LcgState_63EC04 = 1;
    snd_PageIdTableCount_7CCBC4 = 0;

    snd_SetOutput(&osqaudio_MemoryOutput);

    if (snd_Initialize_593C34((int)osqaudio_Frequency, OSQAUDIO_MAX_VOICES, OSQAUDIO_MAX_SONG_VOICES,
                              OSQAUDIO_MAX_EFFECT_VOICES, 1, 0, 0, 0) != 0)
    {
        return false;
    }

    /* The effects are at volume 0 after the start. A fade to the full volume would take away their first block. */
    snd_CcRamps_7D7E80[OSQAUDIO_EFFECT_VOLUME_GROUP].currentValue = OSQAUDIO_MAX_VOLUME << 16;

    return true;
}

static void osqaudio_StopSpeech(void)
{
    if (!snd_StreamCodecInitialized_702AED)
    {
        return;
    }

    snd_StreamCodecClose_59D3FA(osqaudio_Stream);

    /* The shutdown waits until the pump has ended the stream, and nothing else calls the pump. */
    while (snd_IsSoundActive_59D527(osqaudio_Stream))
    {
        snd_StreamFrameHook_59D622();
    }

    snd_StreamShutdown_59DB7C();
}

static void osqaudio_StopLibrary(void)
{
    osqaudio_StopSpeech();
    snd_ShutdownFull_593D46();
    osqaudio_Kind = OSQAUDIO_KIND_NONE;
    osqaudio_StopCalled = false;
    osqaudio_LoopCount = 0;
    free(osqaudio_Song);
    osqaudio_Song = NULL;
}

static void osqaudio_CloseLibrary(void)
{
    osqaudio_StopLibrary();
    osqaudio_FreeGroups(&osqaudio_Groups);
    free(osqaudio_SpeechBank);
    osqaudio_SpeechBank = NULL;
    osqaudio_SpeechCount = 0;
}

/* Ends the sound and brings the library back to its first state. */
static int32_t osqaudio_ResetLibrary(void)
{
    osqaudio_StopLibrary();

    if (!osqaudio_StartLibrary())
    {
        osqaudio_CloseLibrary();
        return OSQAUDIO_ERROR_START;
    }

    return OSQAUDIO_OK;
}

static bool osqaudio_RegisterGroup(uint32_t groupId)
{
    return groupId <= OSQAUDIO_MAX_ID &&
           snd_InitInstrument_596DB2((snd_AudioGroup *)osqaudio_Groups.proj, (uint16_t)groupId, osqaudio_Groups.samp,
                                     (uint16_t *)osqaudio_Groups.sdir,
                                     (snd_AudioGroupPoolHeader *)osqaudio_Groups.pool) != 0;
}

static uint32_t osqaudio_GetState(void)
{
    bool active = false;

    switch (osqaudio_Kind)
    {
        case OSQAUDIO_KIND_NONE:
            return OSQAUDIO_STATE_STOPPED;

        case OSQAUDIO_KIND_SONG:
            active = snd_IsPageHandleValid_59471A(osqaudio_Handle);
            break;

        case OSQAUDIO_KIND_EFFECT:
            active = snd_ValidateVid_58EE9C(osqaudio_Handle) != -1;
            break;

        case OSQAUDIO_KIND_SPEECH:
            active = snd_IsSoundActive_59D527(osqaudio_Stream);
            break;
    }

    if (active && !osqaudio_StopCalled)
    {
        return OSQAUDIO_STATE_PLAYING;
    }

    /* The poll gives 0 while a channel sounds. */
    return active || snd_PollMixer_593788() == 0 ? OSQAUDIO_STATE_DECAYING : OSQAUDIO_STATE_STOPPED;
}

/* Loads and starts, called with the precision of the mixer */

static int32_t osqaudio_CheckGroups(const struct osqaudio_groups *groups, uint32_t projSize, uint32_t poolSize,
                                    uint32_t sdirSize, uint32_t sampSize, const char **problem)
{
    const char *text = snd_CheckProj(groups->proj, projSize);

    if (text != NULL)
    {
        osqaudio_SetProblem(problem, text);
        return OSQAUDIO_ERROR_PROJ;
    }

    text = snd_CheckPool(groups->pool, poolSize);

    if (text != NULL)
    {
        osqaudio_SetProblem(problem, text);
        return OSQAUDIO_ERROR_POOL;
    }

    text = snd_CheckSamples(groups->sdir, sdirSize, (size_t)sampSize + SND_SAMPLE_PADDING);

    if (text != NULL)
    {
        osqaudio_SetProblem(problem, text);
        return OSQAUDIO_ERROR_SAMPLES;
    }

    return OSQAUDIO_OK;
}

static int32_t osqaudio_BeginSong(uint32_t groupId, uint32_t songId, const void *song, uint32_t size, uint32_t loop,
                                  const char **problem)
{
    const char *text;
    unsigned int page;

    if (song == NULL || size == 0)
    {
        return OSQAUDIO_ERROR_ARGUMENT;
    }

    if (osqaudio_Groups.proj == NULL)
    {
        return OSQAUDIO_ERROR_NOT_LOADED;
    }

    osqaudio_Song = osqaudio_CopyFile(song, size, 0);

    if (osqaudio_Song == NULL)
    {
        return OSQAUDIO_ERROR_MEMORY;
    }

    text = snd_CheckSong(osqaudio_Song, size);

    if (text != NULL)
    {
        osqaudio_SetProblem(problem, text);
        return OSQAUDIO_ERROR_SONG;
    }

    if (songId > OSQAUDIO_MAX_ID || !osqaudio_RegisterGroup(groupId))
    {
        return OSQAUDIO_ERROR_NOT_FOUND;
    }

    page = snd_StartSongPageLocked_597258((uint16_t)groupId, (uint16_t)songId, osqaudio_Song, NULL);

    if (page == OSQAUDIO_NO_SONG)
    {
        return OSQAUDIO_ERROR_NOT_FOUND;
    }

    snd_PageSetVolumeLocked_594EE1(OSQAUDIO_MAX_VOLUME, 0, page, 0);
    snd_PageSetLoop_594AC8(page, loop != 0);
    osqaudio_Handle = page;
    osqaudio_Kind = OSQAUDIO_KIND_SONG;

    return OSQAUDIO_OK;
}

static bool osqaudio_IsLevel(uint32_t value)
{
    return value <= OSQAUDIO_MAX_VOLUME || value == OSQAUDIO_DEFAULT;
}

static int32_t osqaudio_BeginEffect(uint32_t groupId, uint32_t effectId, uint32_t volume, uint32_t pan)
{
    int voice;

    if (!osqaudio_IsLevel(volume) || !osqaudio_IsLevel(pan))
    {
        return OSQAUDIO_ERROR_ARGUMENT;
    }

    if (osqaudio_Groups.proj == NULL)
    {
        return OSQAUDIO_ERROR_NOT_LOADED;
    }

    if (effectId > OSQAUDIO_MAX_ID || !osqaudio_RegisterGroup(groupId))
    {
        return OSQAUDIO_ERROR_NOT_FOUND;
    }

    voice = snd_KeyOnPageLocked_58EE59((int16_t)effectId, (uint8_t)volume, (uint8_t)pan);

    if (voice == -1)
    {
        return OSQAUDIO_ERROR_NOT_FOUND;
    }

    osqaudio_Handle = (unsigned int)voice;
    osqaudio_Kind = OSQAUDIO_KIND_EFFECT;

    return OSQAUDIO_OK;
}

static int32_t osqaudio_BeginSpeech(uint32_t index)
{
    if (osqaudio_SpeechBank == NULL)
    {
        return OSQAUDIO_ERROR_NOT_LOADED;
    }

    if (index >= osqaudio_SpeechCount)
    {
        return OSQAUDIO_ERROR_NOT_FOUND;
    }

    snd_StreamInit_59DAAF();
    snd_StreamCacheFormat_59DA6A(osqaudio_SpeechBank, 0);

    /* Rate of the bank, full volume, center, no surround, no reverb. */
    osqaudio_Stream = snd_StreamCodecOpen_59D0B0(index, 0, 0xFF, OSQAUDIO_MAX_VOLUME, 64, 0, 0);

    if (osqaudio_Stream == (void *)-1)
    {
        osqaudio_StopSpeech();
        return OSQAUDIO_ERROR_MEMORY;
    }

    osqaudio_Kind = OSQAUDIO_KIND_SPEECH;

    return OSQAUDIO_OK;
}

/* Exports */

uint32_t __cdecl osqaudio_GetAbiVersion(void)
{
    return OSQAUDIO_ABI_VERSION;
}

int32_t __cdecl osqaudio_Open(uint32_t frequency, uint32_t *blockFrames)
{
    unsigned int controlWord;
    bool started;

    if (snd_IsInitialized_593DB0())
    {
        return OSQAUDIO_ERROR_ALREADY_OPEN;
    }

    if (blockFrames == NULL || (frequency != 11025 && frequency != 22050 && frequency != 44100))
    {
        return OSQAUDIO_ERROR_ARGUMENT;
    }

    osqaudio_Frequency = frequency;
    controlWord = osqaudio_SetMixerPrecision();
    started = osqaudio_StartLibrary();
    osqaudio_RestorePrecision(controlWord);

    if (!started)
    {
        return OSQAUDIO_ERROR_START;
    }

    *blockFrames = (uint32_t)snd_TicksPerBuffer_7CCBCC;

    return OSQAUDIO_OK;
}

int32_t __cdecl osqaudio_LoadGroups(const void *proj, uint32_t projSize, const void *pool, uint32_t poolSize,
                                    const void *sdir, uint32_t sdirSize, const void *samp, uint32_t sampSize,
                                    const char **problem)
{
    struct osqaudio_groups groups;
    unsigned int controlWord;
    int32_t result;

    osqaudio_SetProblem(problem, NULL);

    if (!snd_IsInitialized_593DB0())
    {
        return OSQAUDIO_ERROR_NOT_OPEN;
    }

    if (proj == NULL || pool == NULL || sdir == NULL || samp == NULL || projSize == 0 || poolSize == 0 ||
        sdirSize == 0 || sampSize == 0)
    {
        return OSQAUDIO_ERROR_ARGUMENT;
    }

    groups.proj = osqaudio_CopyFile(proj, projSize, 0);
    groups.pool = osqaudio_CopyFile(pool, poolSize, 0);
    groups.sdir = osqaudio_CopyFile(sdir, sdirSize, 0);
    groups.samp = osqaudio_CopyFile(samp, sampSize, SND_SAMPLE_PADDING);

    if (groups.proj == NULL || groups.pool == NULL || groups.sdir == NULL || groups.samp == NULL)
    {
        osqaudio_FreeGroups(&groups);
        return OSQAUDIO_ERROR_MEMORY;
    }

    result = osqaudio_CheckGroups(&groups, projSize, poolSize, sdirSize, sampSize, problem);

    if (result != OSQAUDIO_OK)
    {
        osqaudio_FreeGroups(&groups);
        return result;
    }

    controlWord = osqaudio_SetMixerPrecision();
    result = osqaudio_ResetLibrary();
    osqaudio_RestorePrecision(controlWord);

    if (result != OSQAUDIO_OK)
    {
        osqaudio_FreeGroups(&groups);
        return result;
    }

    osqaudio_FreeGroups(&osqaudio_Groups);
    osqaudio_Groups = groups;

    return OSQAUDIO_OK;
}

static uint32_t osqaudio_ReadSpeechCount(const uint8_t *bank)
{
    return ((uint32_t)bank[0] << 24) | ((uint32_t)bank[1] << 16) | ((uint32_t)bank[2] << 8) | (uint32_t)bank[3];
}

/* Checks a bank with the padding behind it. */
static const char *osqaudio_CheckSpeechBank(const uint8_t *bank, uint32_t size)
{
    size_t checkedSize = size;

    /* The padding is there for the streams. It must not stand in for a missing part of the entry table. */
    if (size >= sizeof(uint32_t) && osqaudio_ReadSpeechCount(bank) <= size / sizeof(uint32_t) - 1)
    {
        checkedSize += OSQAUDIO_SPEECH_PADDING;
    }

    return snd_CheckSpeech(bank, checkedSize);
}

int32_t __cdecl osqaudio_LoadSpeech(const void *bank, uint32_t size, uint32_t *entryCount, const char **problem)
{
    unsigned int controlWord;
    const char *text;
    uint8_t *copy;
    int32_t result;

    osqaudio_SetProblem(problem, NULL);

    if (!snd_IsInitialized_593DB0())
    {
        return OSQAUDIO_ERROR_NOT_OPEN;
    }

    if (bank == NULL || size == 0 || entryCount == NULL)
    {
        return OSQAUDIO_ERROR_ARGUMENT;
    }

    copy = osqaudio_CopyFile(bank, size, OSQAUDIO_SPEECH_PADDING);

    if (copy == NULL)
    {
        return OSQAUDIO_ERROR_MEMORY;
    }

    text = osqaudio_CheckSpeechBank(copy, size);

    if (text != NULL)
    {
        free(copy);
        osqaudio_SetProblem(problem, text);
        return OSQAUDIO_ERROR_SPEECH;
    }

    controlWord = osqaudio_SetMixerPrecision();
    result = osqaudio_ResetLibrary();
    osqaudio_RestorePrecision(controlWord);

    if (result != OSQAUDIO_OK)
    {
        free(copy);
        return result;
    }

    free(osqaudio_SpeechBank);
    osqaudio_SpeechBank = copy;
    osqaudio_SpeechCount = osqaudio_ReadSpeechCount(copy);
    *entryCount = osqaudio_SpeechCount;

    return OSQAUDIO_OK;
}

int32_t __cdecl osqaudio_StartSong(uint32_t groupId, uint32_t songId, const void *song, uint32_t size, uint32_t loop,
                                   const char **problem)
{
    unsigned int controlWord;
    int32_t result;

    osqaudio_SetProblem(problem, NULL);

    if (!snd_IsInitialized_593DB0())
    {
        return OSQAUDIO_ERROR_NOT_OPEN;
    }

    controlWord = osqaudio_SetMixerPrecision();
    result = osqaudio_ResetLibrary();

    if (result == OSQAUDIO_OK)
    {
        result = osqaudio_BeginSong(groupId, songId, song, size, loop, problem);
    }

    osqaudio_RestorePrecision(controlWord);

    return result;
}

int32_t __cdecl osqaudio_StartEffect(uint32_t groupId, uint32_t effectId, uint32_t volume, uint32_t pan)
{
    unsigned int controlWord;
    int32_t result;

    if (!snd_IsInitialized_593DB0())
    {
        return OSQAUDIO_ERROR_NOT_OPEN;
    }

    controlWord = osqaudio_SetMixerPrecision();
    result = osqaudio_ResetLibrary();

    if (result == OSQAUDIO_OK)
    {
        result = osqaudio_BeginEffect(groupId, effectId, volume, pan);
    }

    osqaudio_RestorePrecision(controlWord);

    return result;
}

int32_t __cdecl osqaudio_StartSpeech(uint32_t index)
{
    unsigned int controlWord;
    int32_t result;

    if (!snd_IsInitialized_593DB0())
    {
        return OSQAUDIO_ERROR_NOT_OPEN;
    }

    controlWord = osqaudio_SetMixerPrecision();
    result = osqaudio_ResetLibrary();

    if (result == OSQAUDIO_OK)
    {
        result = osqaudio_BeginSpeech(index);
    }

    osqaudio_RestorePrecision(controlWord);

    return result;
}

int32_t __cdecl osqaudio_Stop(void)
{
    unsigned int controlWord;
    uint32_t state;

    if (!snd_IsInitialized_593DB0())
    {
        return OSQAUDIO_ERROR_NOT_OPEN;
    }

    controlWord = osqaudio_SetMixerPrecision();
    state = osqaudio_GetState();

    if (state == OSQAUDIO_STATE_PLAYING)
    {
        osqaudio_StopCalled = true;

        if (osqaudio_Kind == OSQAUDIO_KIND_SONG)
        {
            snd_SongPageStopLocked_594A6A(osqaudio_Handle);
        }
        else if (osqaudio_Kind == OSQAUDIO_KIND_EFFECT)
        {
            snd_BroadcastKeyOffLocked_58F878(osqaudio_Handle);
        }
        else
        {
            snd_StreamCodecClose_59D3FA(osqaudio_Stream);
        }
    }
    else if (state == OSQAUDIO_STATE_DECAYING && osqaudio_Kind != OSQAUDIO_KIND_SPEECH)
    {
        /* Not for speech: a stream needs its channel until the pump has ended it, a few calls later. */
        snd_StopAll_592E45();
    }

    osqaudio_RestorePrecision(controlWord);

    return OSQAUDIO_OK;
}

int32_t __cdecl osqaudio_GetStatus(uint32_t *state, uint32_t *loopCount)
{
    if (!snd_IsInitialized_593DB0())
    {
        return OSQAUDIO_ERROR_NOT_OPEN;
    }

    if (state == NULL)
    {
        return OSQAUDIO_ERROR_ARGUMENT;
    }

    *state = osqaudio_GetState();

    if (loopCount != NULL)
    {
        *loopCount = osqaudio_LoopCount;
    }

    return OSQAUDIO_OK;
}

/* Mixes one block. false = not a whole block. */
static bool osqaudio_RenderBlock(int16_t *samples)
{
    int i;

    for (i = 0; i < OSQAUDIO_PUMP_CALLS_PER_BLOCK && osqaudio_Pump != NULL; ++i)
    {
        osqaudio_Pump();
    }

    osqaudio_BlockTarget = samples;
    osqaudio_MixedBytes = 0;
    snd_MixBufferFill_59756E();
    osqaudio_BlockTarget = NULL;

    /* The count is lost when the song ends. */
    if (osqaudio_Kind == OSQAUDIO_KIND_SONG && snd_IsPageHandleValid_59471A(osqaudio_Handle))
    {
        osqaudio_LoopCount = snd_PageGetLoopCount_594668(osqaudio_Handle);
    }

    return osqaudio_MixedBytes == osqaudio_BlockBytes();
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
        if (!osqaudio_RenderBlock(samples))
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

    /* Does nothing when the library is not open. */
    osqaudio_CloseLibrary();
    osqaudio_RestorePrecision(controlWord);

    return OSQAUDIO_OK;
}
