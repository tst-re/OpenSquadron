/**
 * @file snd_test_device.c
 * @brief Stand-ins for DirectSound, the multimedia timer and the hook of the HAL library (see snd_test_device.h).
 */

#include <windows.h>
#include <mmsystem.h>

/* Defines IID_IDirectSoundNotify, which the library asks the buffer for. */
#include <initguid.h>
#include <dsound.h>

#include <stdlib.h>
#include <string.h>

#include "hal/hooks.h"
#include "snd/snd_vm.h"
#include "snd_dsound/snd_dsound.h"

#include "snd_test_device.h"
#include "snd_test_render.h"

/* HAL: the 10 ms hook */

static hal_hook_callback test_PumpHook;

char __fastcall hal_RegisterHook_57C700(hal_hook_callback callback)
{
    test_PumpHook = callback;
    return 1;
}

void __fastcall hal_UnregisterHook_57C730(hal_hook_callback callback)
{
    if (test_PumpHook == callback)
    {
        test_PumpHook = NULL;
    }
}

/* Multimedia timer: keeps the callback, snd_test_FireTimer calls it */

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
static bool test_NoDevice;
static DWORD test_BlockBytes; /* bytes mixed since the last call, more than the array holds = too many */

static DWORD test_ExpectedBlockBytes(void)
{
    return (DWORD)snd_TicksPerBuffer_7CCBCC * test_Format.nBlockAlign;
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

    if (test_NoDevice)
    {
        return DSERR_NODRIVER;
    }

    *device = &test_Device;
    ++test_OpenObjects;

    return DS_OK;
}

HRESULT WINAPI DirectSoundEnumerateA(_In_ LPDSENUMCALLBACKA callback, _In_opt_ LPVOID context)
{
    callback(NULL, "test device", "", context);
    return DS_OK;
}

/* Control */

void snd_test_SetNoDevice(bool noDevice)
{
    test_NoDevice = noDevice;
}

const int16_t *snd_test_FireTimer(void)
{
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

void snd_test_FreeDevice(void)
{
    free(test_Buffer);
    test_Buffer = NULL;
    test_BufferBytes = 0;
}

struct snd_test_device_state snd_test_GetDeviceState(void)
{
    struct snd_test_device_state state;

    state.openObjects = test_OpenObjects;
    state.timerPeriods = test_TimerPeriods;
    state.timerRunning = test_TimerCallback != NULL;
    state.pumpRunning = test_PumpHook != NULL;
    state.playing = (test_Status & DSBSTATUS_PLAYING) != 0;
    state.bufferBytes = (int)test_BufferBytes;
    state.writePosition = (int)test_WritePosition;
    state.frequency = (int)test_Format.nSamplesPerSec;
    state.channels = test_Format.nChannels;
    state.bitsPerSample = test_Format.wBitsPerSample;

    return state;
}
