/**
 * @file snd_test_render.c
 * @brief The sound library on a stand-in for the sound device (see snd_test_render.h).
 */

#include <windows.h>
#include <mmsystem.h>

/* Defines IID_IDirectSoundNotify, which the library asks the buffer for. */
#include <initguid.h>
#include <dsound.h>

#include <float.h>
#include <stdlib.h>
#include <string.h>

#include "snd_internal.h"
#include "snd_dsound/snd_dsound.h"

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

/* HAL: the 10 ms hook */

static void (*test_PumpHook)(void);

char __fastcall hal_RegisterHook_57C700(void (*callback)(void));
void __fastcall hal_UnregisterHook_57C730(void (*callback)(void));

char __fastcall hal_RegisterHook_57C700(void (*callback)(void))
{
    test_PumpHook = callback;
    return 1;
}

void __fastcall hal_UnregisterHook_57C730(void (*callback)(void))
{
    if (test_PumpHook == callback)
    {
        test_PumpHook = NULL;
    }
}

/* Multimedia timer: keeps the callback, snd_test_RenderBlock calls it */

static LPTIMECALLBACK test_TimerCallback;
static DWORD_PTR test_TimerUser;
static int test_TimerPeriods;

static MMRESULT WINAPI test_TimeSetEvent(UINT delay, UINT resolution, LPTIMECALLBACK callback, DWORD_PTR user,
                                         UINT flags)
{
    (void)delay;
    (void)resolution;
    (void)flags;
    test_TimerCallback = callback;
    test_TimerUser = user;

    return 1;
}

static MMRESULT WINAPI test_TimeKillEvent(UINT timerId)
{
    (void)timerId;
    test_TimerCallback = NULL;
    return TIMERR_NOERROR;
}

static MMRESULT WINAPI test_TimeBeginPeriod(UINT period)
{
    (void)period;
    ++test_TimerPeriods;
    return TIMERR_NOERROR;
}

static MMRESULT WINAPI test_TimeEndPeriod(UINT period)
{
    (void)period;
    --test_TimerPeriods;
    return TIMERR_NOERROR;
}

/* The library calls winmm through import pointers. The test program does not link winmm.lib; the linker takes these
 * pointers in its place. */
extern MMRESULT(WINAPI *const test_ImportTimeSetEvent)(UINT, UINT, LPTIMECALLBACK, DWORD_PTR, UINT);
extern MMRESULT(WINAPI *const test_ImportTimeKillEvent)(UINT);
extern MMRESULT(WINAPI *const test_ImportTimeBeginPeriod)(UINT);
extern MMRESULT(WINAPI *const test_ImportTimeEndPeriod)(UINT);

MMRESULT(WINAPI *const test_ImportTimeSetEvent)(UINT, UINT, LPTIMECALLBACK, DWORD_PTR, UINT) = test_TimeSetEvent;
MMRESULT(WINAPI *const test_ImportTimeKillEvent)(UINT) = test_TimeKillEvent;
MMRESULT(WINAPI *const test_ImportTimeBeginPeriod)(UINT) = test_TimeBeginPeriod;
MMRESULT(WINAPI *const test_ImportTimeEndPeriod)(UINT) = test_TimeEndPeriod;

#pragma comment(linker, "/alternatename:__imp__timeSetEvent@20=_test_ImportTimeSetEvent")
#pragma comment(linker, "/alternatename:__imp__timeKillEvent@4=_test_ImportTimeKillEvent")
#pragma comment(linker, "/alternatename:__imp__timeBeginPeriod@4=_test_ImportTimeBeginPeriod")
#pragma comment(linker, "/alternatename:__imp__timeEndPeriod@4=_test_ImportTimeEndPeriod")

/* DirectSound: one device with a primary and a secondary buffer. Methods the library does not call are NULL. */

static int test_OpenObjects;
static WAVEFORMATEX test_Format;
static uint8_t *test_Buffer; /* the ring the library writes to */
static DWORD test_BufferBytes;
static DWORD test_Status;
static DWORD test_WritePosition; /* end of the last block in the ring */
static uint8_t test_Block[SND_TEST_MAX_BLOCK_FRAMES * SND_TEST_CHANNELS * sizeof(int16_t)];
static DWORD test_BlockBytes; /* bytes mixed since the last call, more than the array holds = too many */

static DWORD test_ExpectedBlockBytes(void)
{
    return (DWORD)snd_test_BlockFrames() * test_Format.nBlockAlign;
}

static HRESULT STDMETHODCALLTYPE test_BufferQueryInterface(IDirectSoundBuffer *self, REFIID iid, void **object)
{
    (void)self;
    (void)iid;
    /* No IDirectSoundNotify: the library then mixes from the timer callback instead of a thread of its own. */
    *object = NULL;

    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE test_BufferRelease(IDirectSoundBuffer *self)
{
    (void)self;
    --test_OpenObjects;
    return 0;
}

static HRESULT STDMETHODCALLTYPE test_BufferGetCaps(IDirectSoundBuffer *self, LPDSBCAPS caps)
{
    (void)self;
    caps->dwBufferBytes = test_BufferBytes;
    return DS_OK;
}

static HRESULT STDMETHODCALLTYPE test_BufferGetCurrentPosition(IDirectSoundBuffer *self, LPDWORD play, LPDWORD write)
{
    (void)self;
    /* The library fills the ring up to a fixed distance ahead of the play position. This position leaves room for one
     * block. */
    *play = (test_WritePosition + test_BufferBytes + test_ExpectedBlockBytes() - (DWORD)snd_MixAheadBytes_6E199C) %
            test_BufferBytes;
    *write = *play;

    return DS_OK;
}

static HRESULT STDMETHODCALLTYPE test_BufferGetStatus(IDirectSoundBuffer *self, LPDWORD status)
{
    (void)self;
    *status = test_Status;
    return DS_OK;
}

static HRESULT STDMETHODCALLTYPE test_BufferLock(IDirectSoundBuffer *self, DWORD offset, DWORD bytes, LPVOID *part1,
                                                 LPDWORD bytes1, LPVOID *part2, LPDWORD bytes2, DWORD flags)
{
    (void)self;
    (void)flags;

    if (offset >= test_BufferBytes || bytes > test_BufferBytes)
    {
        return DSERR_INVALIDPARAM;
    }

    *part1 = test_Buffer + offset;
    *bytes1 = min(bytes, test_BufferBytes - offset);
    *bytes2 = bytes - *bytes1;
    *part2 = *bytes2 != 0 ? test_Buffer : NULL;

    return DS_OK;
}

static void test_KeepMixedBytes(const void *data, DWORD bytes)
{
    if (test_BlockBytes + bytes <= sizeof(test_Block))
    {
        memcpy(test_Block + test_BlockBytes, data, bytes);
    }

    test_BlockBytes += bytes;
}

static HRESULT STDMETHODCALLTYPE test_BufferUnlock(IDirectSoundBuffer *self, LPVOID part1, DWORD bytes1, LPVOID part2,
                                                   DWORD bytes2)
{
    (void)self;
    test_KeepMixedBytes(part1, bytes1);

    if (bytes2 != 0)
    {
        test_KeepMixedBytes(part2, bytes2);
    }

    test_WritePosition = ((DWORD)((uint8_t *)part1 - test_Buffer) + bytes1 + bytes2) % test_BufferBytes;

    return DS_OK;
}

static HRESULT STDMETHODCALLTYPE test_BufferPlay(IDirectSoundBuffer *self, DWORD reserved, DWORD priority, DWORD flags)
{
    (void)self;
    (void)reserved;
    (void)priority;
    (void)flags;
    test_Status = DSBSTATUS_PLAYING | DSBSTATUS_LOOPING;
    /* The library starts to write at the start of the ring again. */
    test_WritePosition = 0;

    return DS_OK;
}

static HRESULT STDMETHODCALLTYPE test_BufferStop(IDirectSoundBuffer *self)
{
    (void)self;
    test_Status = 0;
    return DS_OK;
}

static HRESULT STDMETHODCALLTYPE test_BufferSetFormat(IDirectSoundBuffer *self, LPCWAVEFORMATEX format)
{
    (void)self;
    test_Format = *format;
    return DS_OK;
}

static HRESULT STDMETHODCALLTYPE test_BufferSetVolume(IDirectSoundBuffer *self, LONG volume)
{
    (void)self;
    (void)volume;
    return DS_OK;
}

static HRESULT STDMETHODCALLTYPE test_BufferRestore(IDirectSoundBuffer *self)
{
    (void)self;
    return DS_OK;
}

static IDirectSoundBufferVtbl test_BufferMethods = {
    .QueryInterface = test_BufferQueryInterface,
    .Release = test_BufferRelease,
    .GetCaps = test_BufferGetCaps,
    .GetCurrentPosition = test_BufferGetCurrentPosition,
    .GetStatus = test_BufferGetStatus,
    .Lock = test_BufferLock,
    .Play = test_BufferPlay,
    .SetFormat = test_BufferSetFormat,
    .SetVolume = test_BufferSetVolume,
    .Stop = test_BufferStop,
    .Unlock = test_BufferUnlock,
    .Restore = test_BufferRestore,
};
static IDirectSoundBuffer test_PrimaryBuffer = {&test_BufferMethods};
static IDirectSoundBuffer test_SecondaryBuffer = {&test_BufferMethods};

static ULONG STDMETHODCALLTYPE test_DeviceRelease(IDirectSound *self)
{
    (void)self;
    --test_OpenObjects;
    return 0;
}

static HRESULT STDMETHODCALLTYPE test_DeviceCreateSoundBuffer(IDirectSound *self, LPCDSBUFFERDESC description,
                                                              LPDIRECTSOUNDBUFFER *buffer, LPUNKNOWN outer)
{
    (void)self;
    (void)outer;

    if ((description->dwFlags & DSBCAPS_PRIMARYBUFFER) != 0)
    {
        *buffer = &test_PrimaryBuffer;
        ++test_OpenObjects;
        return DS_OK;
    }

    free(test_Buffer);
    test_Buffer = calloc(1, description->dwBufferBytes);

    if (test_Buffer == NULL)
    {
        return DSERR_OUTOFMEMORY;
    }

    test_BufferBytes = description->dwBufferBytes;
    test_WritePosition = 0;
    test_Status = 0;
    *buffer = &test_SecondaryBuffer;
    ++test_OpenObjects;

    return DS_OK;
}

static HRESULT STDMETHODCALLTYPE test_DeviceGetCaps(IDirectSound *self, LPDSCAPS caps)
{
    (void)self;
    caps->dwFlags = DSCAPS_PRIMARYSTEREO | DSCAPS_PRIMARY16BIT;
    return DS_OK;
}

static HRESULT STDMETHODCALLTYPE test_DeviceSetCooperativeLevel(IDirectSound *self, HWND window, DWORD level)
{
    (void)self;
    (void)window;
    (void)level;

    return DS_OK;
}

static IDirectSoundVtbl test_DeviceMethods = {
    .Release = test_DeviceRelease,
    .CreateSoundBuffer = test_DeviceCreateSoundBuffer,
    .GetCaps = test_DeviceGetCaps,
    .SetCooperativeLevel = test_DeviceSetCooperativeLevel,
};
static IDirectSound test_Device = {&test_DeviceMethods};

_Check_return_ HRESULT WINAPI DirectSoundCreate(_In_opt_ LPCGUID guid, _Outptr_ LPDIRECTSOUND *device,
                                                _Pre_null_ LPUNKNOWN outer)
{
    (void)guid;
    (void)outer;
    *device = &test_Device;
    ++test_OpenObjects;

    return DS_OK;
}

HRESULT WINAPI DirectSoundEnumerateA(_In_ LPDSENUMCALLBACKA callback, _In_opt_ LPVOID context)
{
    callback(NULL, "test device", "", context);
    return DS_OK;
}

/* Start, blocks, stop */

/* x87 control word of the test before the mixer loads its own. */
static unsigned int test_SavedControlWord;

static void test_ResetRenderState(void)
{
    memset(snd_Voices_7D1F80, 0, sizeof(snd_Voices_7D1F80));
    snd_LcgState_63EC04 = 1;
}

bool snd_test_Start(const struct snd_test_settings *settings)
{
    test_SavedControlWord = _control87(0, 0);
    test_ResetRenderState();
    snd_SetOutput(&snd_DSoundOutput);
    return snd_Initialize_593C34(settings->frequency, settings->maxChannels, (char)settings->maxMelodicVoices,
                                 (char)settings->maxStreamingVoices, (char)settings->flags, settings->config,
                                 (char)settings->levelFlags, 0) == 0;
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
    free(test_Buffer);
    test_Buffer = NULL;
    test_BufferBytes = 0;

    /* The first timer callback has set the precision of the mix thread; here that is the thread of the test. */
    _control87(test_SavedControlWord, _MCW_EM | _MCW_PC | _MCW_RC);
}

int snd_test_BlockFrames(void)
{
    return snd_TicksPerBuffer_7CCBCC;
}

static void test_RunPump(void)
{
    if (test_PumpHook != NULL)
    {
        test_PumpHook();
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

    if (test_TimerCallback != NULL)
    {
        test_TimerCallback(1, 0, test_TimerUser, 0, 0);
    }

    if (test_BlockBytes == 0 || test_BlockBytes != test_ExpectedBlockBytes() || test_BlockBytes > sizeof(test_Block))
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

struct snd_test_device_state snd_test_GetDeviceState(void)
{
    struct snd_test_device_state state;

    state.openObjects = test_OpenObjects;
    state.timerPeriods = test_TimerPeriods;
    state.timerRunning = test_TimerCallback != NULL;
    state.pumpRunning = test_PumpHook != NULL;
    state.playing = (test_Status & DSBSTATUS_PLAYING) != 0;
    state.frequency = (int)test_Format.nSamplesPerSec;
    state.channels = test_Format.nChannels;
    state.bitsPerSample = test_Format.wBitsPerSample;

    return state;
}
