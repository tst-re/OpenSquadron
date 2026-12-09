/**
 * @file snd_dsound.c
 * @brief DirectSound output backend: secondary-buffer lock / unlock, the
 *        per-tick mix-buffer pump, the periodic mix trigger
 *        (IDirectSoundNotify worker thread / winmm timer fallback),
 *        device enumeration, format negotiation, buffer creation and
 *        teardown, and the driver / mixer configuration glue.
 *
 * The per-tick DSP (snd_StreamRingsPreMix / snd_MixChannels / snd_SynthTick /
 * snd_WriteMixOutput / snd_StreamRingsPostMix) renders into a staging buffer
 * that is copied into a DirectSound secondary buffer whose write cursor is
 * kept snd_MixAheadBytes_6E199C ahead of the play cursor. The pump runs on
 * the winmm timer thread (or the notify thread) inside snd_MixSemaphore_6E195C.
 *
 * Address cluster 0x597280..0x59852F, plus the CRT float-to-int helper
 * snd_ftol_59E130 used by the mix pump.
 *
 * Original source file: snd.c (binary).
 */

#define _CRT_NON_CONFORMING_SWPRINTFS
#pragma warning(disable : 4996)

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>

#include "snd/snd.h"
#include "snd/snd_3d.h"
#include "snd/snd_device.h"
#include "snd/snd_mixdsp.h"
#include "snd/snd_mixer.h"
#include "snd/snd_registry.h"
#include "snd/snd_render.h"
#include "snd/snd_songpage.h"
#include "snd/snd_stream.h"
#include "snd/snd_vm.h"

#include "snd_internal.h"

static int snd_ftol_59E130(double x);
static BOOL CALLBACK snd_pDSEnumCallback_59813E(LPGUID guid, LPCSTR description,
                                                LPCSTR module, LPVOID context);

/*
 * Load-image note: the zero-initialised globals below whose EXE virtual
 * addresses are at or past the .data section's raw-data end (0x645C00) are
 * zero-filled by the loader at runtime. The decompiler's data export renders such
 * uninitialized bytes as phantom 0xFF, which round-trips into bogus
 * -1 / 255 / 65535 / 0xFFFFFFFF / NaN / PTR_FF seeds. They are corrected
 * to zero-init here to match the shipped load image. See
 * src/libs/roguepc/frontend/fonts/src/fonts_glyph.c for the documented precedent.
 */

/* DirectSound failure messages passed to snd_DSErrorTrace_597ECE. */
static const char COULD_NOT_GET_CAPS_OF_SECONDARY_BUFFER_63F408[] =
    "Could not get caps of secondary buffer";
static const char COULD_NOT_CREATE_SECONDARY_BUFFER_63F430[] =
    "Could not create secondary buffer";
static const char COULD_NOT_SET_FORMAT_OF_PRIMARY_BUFFER_63F454[] =
    "Could not set format of primary buffer";
static const char COULD_NOT_CREATE_PRIMARY_SOUND_BUFFER_63F47C[] =
    "Could not create primary sound buffer";
static const char COULD_NOT_GET_DIRECTSOUND_CAPABILITIES_63F4A4[] =
    "Could not get DirectSound capabilities";
static const char COULD_NOT_SET_COOPERATIVE_LEVEL_63F4CC[] =
    "Could not set cooperative level";

/* DirectSound version string (copied into snd_DriverVersion_7DE806). */
static const char DIRECTSOUND_V2_0_NOV_10_1998_63F4EC[] = "DirectSound, V2.0 (Nov 10 1998)";

/* Lock regions of the last secondary-buffer Lock (snd_UnlockBuffer_5973EF). */
static void *snd_LockPtr1_6E1948;

static void *snd_LockPtr2_6E194C;

static DWORD snd_LockBytes1_6E1950;

static DWORD snd_LockBytes2_6E1954;

char snd_IsWinNT_6E1958;

/* Created in snd_NegotiateFormat_597BD2, closed in snd_TeardownDirectSound_59824F.
 * Held by the mixer threads around snd_MixBufferFill_59756E and by the game
 * thread through snd_LockMixer_598530. The offline renderer creates it in
 * snd_OfflineInit when no DirectSound device is brought up. */
HANDLE snd_MixSemaphore_6E195C;

unsigned int snd_FPUControlWord_6E1960 = 0;

/* 1 = app inactive: snd_LockBuffer_597280 stops the buffer and skips mixing. */
char snd_OutputPaused_6E1964;

unsigned int snd_BytesPerFrame_6E1968;

DWORD snd_MixBufferWritePos_6E196C;

void *snd_MixBuffer_6E1970;

unsigned int snd_FramesMixed_6E1974;

UINT snd_TimerId_6E1978;

UINT snd_TimerPeriod_6E197C;

/* 1 until the first winmm timer callback has loaded the FPU control word. */
char snd_TimerFpuResetPending_6E1980;

char snd_UseNotify_6E1981;

HANDLE snd_NotifySemaphore_6E1984;

HANDLE snd_NotifyThread_6E1988;

DWORD snd_NotifyThreadId_6E198C;

unsigned int snd_NotifyCount_6E1990;

DSBPOSITIONNOTIFY *snd_NotifyPositions_6E1994;

HANDLE *snd_NotifyEvents_6E1998;

int snd_MixAheadBytes_6E199C;

char snd_MixerInitialized_6E19A0;

static int snd_LockFailCount_6E19A4;

static int snd_RestoreFailCount_6E19A8;

DWORD snd_LastPerfCounter_6E19AC;

/* Performance counters (profiling only; written, never read by logic). */
unsigned int snd_PeakSamples_7C1D60;

int snd_PerfMix_7C1D64;

snd_ds_device snd_DeviceList_7C1D80[8];

WAVEFORMATEX snd_WaveFormat_7C2620;

int snd_PerfEffects_7C2634;

unsigned int snd_PerfBufferSamples_7C2638;

int snd_PerfPostProcess_7C263C;

/* FPU-path per-voice contexts. The MMX path is always taken; the array
 * is passed to snd_AllocMixer_59AA30 / snd_WriteMixOutput_59A230 as in the
 * binary. */
snd_MixerContext snd_MixerContext_7C2640[64];

IDirectSoundNotify *snd_Notify_7C3B40;

IDirectSoundBuffer *snd_PrimaryBuffer_7C3B44;

IDirectSound *snd_DirectSound_7C3B48;

uint16_t snd_DeviceCount_7C3B4C;

IDirectSoundBuffer *snd_SecondaryBuffer_7C3B50;

DSBCAPS snd_SecondaryBufferCaps_7C3B60;

int snd_PerfFrameDelta_7C3B74;

int snd_PerfUpdate_7C3B78;

uint16_t snd_ActiveDeviceIndex_7C3B7C;

uint8_t snd_ActiveStereo_7DE704;

uint8_t snd_ActiveBitsPerSample_7DE705;

char snd_DeviceName_7DE706[256];

char snd_DriverVersion_7DE806[258];

/** @brief Computes the next DS write window (restore / play / pause handling). */
static char __fastcall snd_LockBuffer_597280(void **outBuf, int *outBytes) {
    int alignedFrames;
    DWORD writePosLinear;
    DWORD playCursor;
    DWORD status;
    int aheadBytes;
    DWORD writeCursor;

    snd_SecondaryBuffer_7C3B50->lpVtbl->GetStatus(snd_SecondaryBuffer_7C3B50, &status);
    if ((status & DSBSTATUS_BUFFERLOST) != 0
        && snd_SecondaryBuffer_7C3B50->lpVtbl->Restore(snd_SecondaryBuffer_7C3B50)) {
        ++snd_RestoreFailCount_6E19A8;
        return 0;
    }
    snd_SecondaryBuffer_7C3B50->lpVtbl->GetStatus(snd_SecondaryBuffer_7C3B50, &status);
    if ((status & DSBSTATUS_PLAYING) != 0) {
        if (snd_OutputPaused_6E1964) {
            snd_SecondaryBuffer_7C3B50->lpVtbl->Stop(snd_SecondaryBuffer_7C3B50);
            return 0;
        }
    } else {
        if (snd_OutputPaused_6E1964) {
            return 0;
        }
        snd_SecondaryBuffer_7C3B50->lpVtbl->Play(snd_SecondaryBuffer_7C3B50, 0, 0, DSBPLAY_LOOPING);
        snd_MixBufferWritePos_6E196C = 0;
    }
    if (snd_SecondaryBuffer_7C3B50->lpVtbl->GetCurrentPosition(snd_SecondaryBuffer_7C3B50,
                                                               &playCursor, &writeCursor)) {
        return 0;
    }
    writePosLinear = snd_MixBufferWritePos_6E196C >= playCursor
                         ? snd_MixBufferWritePos_6E196C
                         : snd_SecondaryBufferCaps_7C3B60.dwBufferBytes + snd_MixBufferWritePos_6E196C;
    aheadBytes = (int)(snd_MixAheadBytes_6E199C + playCursor - writePosLinear);
    if (aheadBytes <= 0) {
        return 0;
    }
    /* Round frames up to a multiple of 16 (the binary clears the low nibble
     * with `and al, 0F0h`). */
    alignedFrames = (aheadBytes / snd_WaveFormat_7C2620.nBlockAlign + 15) & ~0xF;
    aheadBytes = snd_WaveFormat_7C2620.nBlockAlign * alignedFrames;
    *outBuf = snd_MixBuffer_6E1970;
    *outBytes = aheadBytes;
    return 1;
}

/** @brief Copies byteCount bytes of the staging buffer into the DS secondary buffer. */
static char __fastcall snd_UnlockBuffer_5973EF(DWORD byteCount) {
    DWORD remaining = byteCount;

    if (byteCount) {
        if (!snd_SecondaryBuffer_7C3B50->lpVtbl->Lock(
                snd_SecondaryBuffer_7C3B50, snd_MixBufferWritePos_6E196C, byteCount,
                &snd_LockPtr1_6E1948, &snd_LockBytes1_6E1950, &snd_LockPtr2_6E194C,
                &snd_LockBytes2_6E1954, 0)) {
            snd_MixBufferWritePos_6E196C = (remaining + snd_MixBufferWritePos_6E196C)
                                           % snd_SecondaryBufferCaps_7C3B60.dwBufferBytes;
            if (snd_LockBytes1_6E1950) {
                if (remaining < snd_LockBytes1_6E1950) {
                    snd_DwordCopy_597549(snd_LockPtr1_6E1948, snd_MixBuffer_6E1970, remaining);
                    remaining = 0;
                } else {
                    snd_DwordCopy_597549(snd_LockPtr1_6E1948, snd_MixBuffer_6E1970,
                                         snd_LockBytes1_6E1950);
                    remaining -= snd_LockBytes1_6E1950;
                }
            }
            if (remaining) {
                if (remaining < snd_LockBytes2_6E1954) {
                    snd_DwordCopy_597549(snd_LockPtr2_6E194C,
                                         (char *)snd_MixBuffer_6E1970 + snd_LockBytes1_6E1950,
                                         remaining);
                } else {
                    snd_DwordCopy_597549(snd_LockPtr2_6E194C,
                                         (char *)snd_MixBuffer_6E1970 + snd_LockBytes1_6E1950,
                                         snd_LockBytes2_6E1954);
                }
            }
            if (!snd_SecondaryBuffer_7C3B50->lpVtbl->Unlock(
                    snd_SecondaryBuffer_7C3B50, snd_LockPtr1_6E1948, snd_LockBytes1_6E1950,
                    snd_LockPtr2_6E194C, snd_LockBytes2_6E1954)) {
                return 1;
            }
        }
        ++snd_LockFailCount_6E19A4;
    }
    return 0;
}

void snd_DwordCopy_597549(void *dst, const void *src, unsigned int byteCount) {
    unsigned int dwordsLeft = byteCount >> 2;
    uint32_t value;

    do {
        value = *(const uint32_t *)src;
        dst = (char *)dst + 4;
        src = (const char *)src + 4;
        --dwordsLeft;
        *((uint32_t *)dst - 1) = value;
    } while (dwordsLeft);
}

void snd_MixBufferFill_59756E(void) {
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
    if (snd_LastPerfCounter_6E19AC) {
        snd_PerfFrameDelta_7C3B74 = (int)(perfStart.LowPart - snd_LastPerfCounter_6E19AC);
    } else {
        snd_PerfFrameDelta_7C3B74 = 0;
    }
    snd_LastPerfCounter_6E19AC = perfStart.LowPart;
    if (snd_MixerInitialized_6E19A0) {
        if (snd_Initialized_6E1940) {
            QueryPerformanceCounter(&perfStart);
            snd_UpdateSources_58B1A1();
            QueryPerformanceCounter(&perfMid);
            snd_PerfUpdate_7C3B78 = (int)(perfMid.LowPart - perfStart.LowPart);
            if (snd_LockBuffer_597280(&outBuf, &outBytes)) {
                framesLeft = (unsigned int)outBytes / snd_BytesPerFrame_6E1968
                             + snd_TicksPerBuffer_7CCBCC - 1;
                snd_PerfBufferSamples_7C2638 =
                    framesLeft - framesLeft % (unsigned int)snd_TicksPerBuffer_7CCBCC;
                if (framesLeft - framesLeft % (unsigned int)snd_TicksPerBuffer_7CCBCC
                    > snd_PeakSamples_7C1D60) {
                    snd_PeakSamples_7C1D60 = snd_PerfBufferSamples_7C2638;
                }
                frameOffset = 0;
                while (framesLeft >= (unsigned int)snd_TicksPerBuffer_7CCBCC) {
                    snd_StreamRingsPreMix_599FBB();
                    QueryPerformanceCounter(&perfStart);
                    snd_MixChannels_5953E5();
                    QueryPerformanceCounter(&perfMid);
                    snd_SynthTick_591484();
                    QueryPerformanceCounter(&perfEnd);
                    snd_PerfMix_7C1D64 += (int)(perfMid.LowPart - perfStart.LowPart);
                    snd_PerfEffects_7C2634 += (int)(perfEnd.LowPart - perfMid.LowPart);
                    snd_WriteMixOutput_59A230(
                        (int)(intptr_t)snd_MixerContext_7C2640, snd_TicksPerBuffer_7CCBCC,
                        (int16_t *)((char *)outBuf + snd_BytesPerFrame_6E1968 * frameOffset));
                    frameOffset += snd_TicksPerBuffer_7CCBCC;
                    snd_FramesMixed_6E1974 += snd_TicksPerBuffer_7CCBCC;
                    framesLeft -= snd_TicksPerBuffer_7CCBCC;
                    QueryPerformanceCounter(&perfStart);
                    snd_StreamRingsPostMix_599DF6();
                    QueryPerformanceCounter(&perfMid);
                    snd_PerfPostProcess_7C263C += (int)(perfMid.LowPart - perfStart.LowPart);
                }
                snd_UnlockBuffer_5973EF(snd_BytesPerFrame_6E1968 * frameOffset);
            }
        }
    }
}

/** @brief winmm periodic timer callback (TIME_PERIODIC, snd_TimerPeriod_6E197C ms). */
static void CALLBACK snd_TimerMixCallback_597766(UINT uTimerID, UINT uMsg,
                                                 DWORD_PTR dwUser, DWORD_PTR dw1,
                                                 DWORD_PTR dw2) {
    (void)uTimerID;
    (void)uMsg;
    (void)dwUser;
    (void)dw1;
    (void)dw2;
    if (!WaitForSingleObject(snd_NotifySemaphore_6E1984, 0)) {
        WaitForSingleObject(snd_MixSemaphore_6E195C, INFINITE);
        if (snd_TimerFpuResetPending_6E1980) {
            snd_ResetFPU_5977CC();
            snd_TimerFpuResetPending_6E1980 = 0;
        }
        snd_MixBufferFill_59756E();
        ReleaseSemaphore(snd_MixSemaphore_6E195C, 1, 0);
        ReleaseSemaphore(snd_NotifySemaphore_6E1984, 1, 0);
    }
}

void snd_ResetFPU_5977CC(void) {
    __asm {
        finit
        fstcw word ptr snd_FPUControlWord_6E1960
    }
    snd_FPUControlWord_6E1960 &= 0xFFFFFCFF;
    __asm { fldcw word ptr snd_FPUControlWord_6E1960 }
}

/** @brief Notify-thread entry: starts playback and mixes on each notification. */
static DWORD WINAPI snd_NotifyThreadProc_5977F9(LPVOID lpThreadParameter) {
    (void)lpThreadParameter;
    snd_ResetFPU_5977CC();
    snd_SecondaryBuffer_7C3B50->lpVtbl->Play(snd_SecondaryBuffer_7C3B50, 0, 0, DSBPLAY_LOOPING);
    while (WaitForMultipleObjects(snd_NotifyCount_6E1990 + 1, snd_NotifyEvents_6E1998, FALSE,
                                  INFINITE)
           != snd_NotifyCount_6E1990) {
        if (!WaitForSingleObject(snd_NotifySemaphore_6E1984, 0)) {
            WaitForSingleObject(snd_MixSemaphore_6E195C, INFINITE);
            snd_MixBufferFill_59756E();
            ReleaseSemaphore(snd_MixSemaphore_6E195C, 1, 0);
            ReleaseSemaphore(snd_NotifySemaphore_6E1984, 1, 0);
        }
    }
    return 0;
}

void __fastcall snd_SetupMixTimer_59789B(int tickMs, unsigned int bufferSamples,
                                         unsigned int frequency) {
    float samplesPerTick;
    unsigned int i;
    unsigned int j;

    snd_OutputPaused_6E1964 = 0;
    snd_NotifySemaphore_6E1984 = CreateSemaphoreA(0, 1, 1, 0);
    if (!snd_SecondaryBuffer_7C3B50->lpVtbl->QueryInterface(snd_SecondaryBuffer_7C3B50,
                                                            &IID_IDirectSoundNotify,
                                                            (void **)&snd_Notify_7C3B40)) {
        snd_UseNotify_6E1981 = 1;
        samplesPerTick = (float)((double)frequency / 1000.0 * (double)tickMs);
        snd_NotifyCount_6E1990 = (unsigned int)snd_ftol_59E130((double)bufferSamples / samplesPerTick);
        snd_NotifyPositions_6E1994 =
            (DSBPOSITIONNOTIFY *)malloc(8 * snd_NotifyCount_6E1990 + 8);
        if (snd_NotifyPositions_6E1994) {
            snd_NotifyEvents_6E1998 = (HANDLE *)malloc(4 * snd_NotifyCount_6E1990 + 4);
            if (snd_NotifyEvents_6E1998) {
                for (i = 0; i < snd_NotifyCount_6E1990; ++i) {
                    snd_NotifyEvents_6E1998[i] = CreateEventA(0, 0, 0, 0);
                    /* Offset is in frames, not bytes: positions cover only
                     * 1/nBlockAlign of the buffer. */
                    snd_NotifyPositions_6E1994[i].dwOffset =
                        (DWORD)snd_ftol_59E130((double)(int)i * samplesPerTick);
                    snd_NotifyPositions_6E1994[i].hEventNotify = snd_NotifyEvents_6E1998[i];
                }
                snd_NotifyEvents_6E1998[i] = CreateEventA(0, 0, 0, 0);
                snd_NotifyPositions_6E1994[i].dwOffset = DSBPN_OFFSETSTOP;
                snd_NotifyPositions_6E1994[i].hEventNotify = snd_NotifyEvents_6E1998[i];
                if (!snd_Notify_7C3B40->lpVtbl->SetNotificationPositions(
                        snd_Notify_7C3B40, snd_NotifyCount_6E1990 + 1,
                        snd_NotifyPositions_6E1994)) {
                    snd_NotifyThread_6E1988 = CreateThread(0, 0, snd_NotifyThreadProc_5977F9, 0, 0,
                                                           &snd_NotifyThreadId_6E198C);
                    return;
                }
                for (j = 0; j < snd_NotifyCount_6E1990; ++j) {
                    CloseHandle(snd_NotifyEvents_6E1998[j]);
                }
                free(snd_NotifyPositions_6E1994);
                free(snd_NotifyEvents_6E1998);
                snd_Notify_7C3B40->lpVtbl->Release(snd_Notify_7C3B40);
            } else {
                free(snd_NotifyPositions_6E1994);
            }
        }
    }
    snd_Notify_7C3B40 = 0;
    snd_UseNotify_6E1981 = 0;
    snd_TimerPeriod_6E197C = (UINT)tickMs;
    snd_TimerFpuResetPending_6E1980 = 1;
    timeBeginPeriod((UINT)tickMs);
    snd_TimerId_6E1978 = timeSetEvent(snd_TimerPeriod_6E197C, 0, snd_TimerMixCallback_597766, 0,
                                      TIME_PERIODIC);
}

void snd_TeardownTimer_597B39(void) {
    unsigned int i;

    if (snd_UseNotify_6E1981) {
        if (snd_UseNotify_6E1981 == 1) {
            for (i = 0; i < snd_NotifyCount_6E1990; ++i) {
                CloseHandle(snd_NotifyEvents_6E1998[i]);
            }
            snd_Notify_7C3B40->lpVtbl->Release(snd_Notify_7C3B40);
            free(snd_NotifyPositions_6E1994);
        }
    } else {
        timeKillEvent(snd_TimerId_6E1978);
        timeEndPeriod(snd_TimerPeriod_6E197C);
    }
    CloseHandle(snd_NotifySemaphore_6E1984);
}

char __fastcall snd_NegotiateFormat_597BD2(unsigned int *frequency, uint8_t *stereo,
                                           uint8_t *bitsPerSample, int *outBufferSamples,
                                           char *outDeviceName) {
    int nBlockAlign;
    char retCode = 1;
    HRESULT hr;
    DSBUFFERDESC1 secondaryDesc;

    snd_WaveFormat_7C2620.wFormatTag = WAVE_FORMAT_PCM;
    snd_WaveFormat_7C2620.nChannels = (WORD)((*stereo != 0) + 1);
    snd_WaveFormat_7C2620.nSamplesPerSec = *frequency;
    snd_WaveFormat_7C2620.nBlockAlign =
        (WORD)(((int)*bitsPerSample >> 3) * snd_WaveFormat_7C2620.nChannels);
    snd_WaveFormat_7C2620.nAvgBytesPerSec = snd_WaveFormat_7C2620.nBlockAlign * *frequency;
    snd_WaveFormat_7C2620.wBitsPerSample = *bitsPerSample;
    snd_WaveFormat_7C2620.cbSize = 0;
    hr = snd_PrimaryBuffer_7C3B44->lpVtbl->SetFormat(snd_PrimaryBuffer_7C3B44,
                                                     &snd_WaveFormat_7C2620);
    if (hr) {
        snd_DSErrorTrace_597ECE(COULD_NOT_SET_FORMAT_OF_PRIMARY_BUFFER_63F454, hr);
        return retCode;
    }
    memset(&secondaryDesc, 0, sizeof(DSBUFFERDESC1));
    secondaryDesc.dwSize = sizeof(DSBUFFERDESC1);
    secondaryDesc.dwFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_STICKYFOCUS;
    secondaryDesc.dwBufferBytes =
        (snd_WaveFormat_7C2620.nBlockAlign * 2 * *frequency + 15) & 0xFFFFFFF0;
    secondaryDesc.lpwfxFormat = &snd_WaveFormat_7C2620;
    if (snd_IsWinNT_6E1958) {
        secondaryDesc.dwBufferBytes *= 4;
    }
    hr = snd_DirectSound_7C3B48->lpVtbl->CreateSoundBuffer(
        snd_DirectSound_7C3B48, (LPCDSBUFFERDESC)&secondaryDesc, &snd_SecondaryBuffer_7C3B50, 0);
    if (hr) {
        snd_DSErrorTrace_597ECE(COULD_NOT_CREATE_SECONDARY_BUFFER_63F430, hr);
        return retCode;
    }
    memset(&snd_SecondaryBufferCaps_7C3B60, 0, sizeof(DSBCAPS));
    snd_SecondaryBufferCaps_7C3B60.dwSize = sizeof(DSBCAPS);
    hr = snd_SecondaryBuffer_7C3B50->lpVtbl->GetCaps(snd_SecondaryBuffer_7C3B50,
                                                     &snd_SecondaryBufferCaps_7C3B60);
    if (hr) {
        snd_DSErrorTrace_597ECE(COULD_NOT_GET_CAPS_OF_SECONDARY_BUFFER_63F408, hr);
        return retCode;
    }
    snd_MixBuffer_6E1970 = malloc(snd_SecondaryBufferCaps_7C3B60.dwBufferBytes);
    if (!snd_MixBuffer_6E1970) {
        return 3;
    }
    memset(snd_MixBuffer_6E1970, 0, snd_SecondaryBufferCaps_7C3B60.dwBufferBytes);
    snd_MixBufferWritePos_6E196C = 0;
    nBlockAlign = snd_WaveFormat_7C2620.nBlockAlign;
    snd_MixAheadBytes_6E199C =
        snd_ftol_59E130((double)*frequency / 1000.0 * 8.5 * (double)40) * nBlockAlign;
    if (snd_IsWinNT_6E1958) {
        snd_MixAheadBytes_6E199C *= 2; /* WinNT: mix-ahead doubled (340 ms -> 680 ms) */
    }
    snd_MixAheadBytes_6E199C = (snd_MixAheadBytes_6E199C + 15) & 0xFFFFFFF0;
    if ((DWORD)snd_MixAheadBytes_6E199C > snd_SecondaryBufferCaps_7C3B60.dwBufferBytes) {
        snd_MixAheadBytes_6E199C = (int)snd_SecondaryBufferCaps_7C3B60.dwBufferBytes;
    }
    snd_SecondaryBuffer_7C3B50->lpVtbl->SetVolume(snd_SecondaryBuffer_7C3B50, 0);
    snd_PrimaryBuffer_7C3B44->lpVtbl->SetVolume(snd_PrimaryBuffer_7C3B44, 0);
    snd_MixSemaphore_6E195C = CreateSemaphoreA(0, 1, 1, 0);
    *outBufferSamples =
        (int)(snd_SecondaryBufferCaps_7C3B60.dwBufferBytes / snd_WaveFormat_7C2620.nBlockAlign);
    snd_SetupMixTimer_59789B(40, (unsigned int)*outBufferSamples, *frequency);
    strcpy(outDeviceName, snd_DeviceList_7C1D80[snd_ActiveDeviceIndex_7C3B7C].name);
    return 0;
}

void __fastcall snd_DSErrorTrace_597ECE(const char *message, HRESULT hr) {
    (void)message;
    (void)hr;
}

char __fastcall snd_InitDirectSound_597EDE(HWND hwnd, unsigned int *frequency, uint8_t *outStereo,
                                           uint8_t *outBitsPerSample, int *outBufferSamples,
                                           char *outDeviceName) {
    HRESULT createHr;
    int i;
    OSVERSIONINFOA versionInfo;
    char retCode;
    DSCAPS caps;
    DSBUFFERDESC1 primaryDesc;
    HRESULT hr;

    *outDeviceName = 0;
    versionInfo.dwOSVersionInfoSize = sizeof(OSVERSIONINFOA);
    GetVersionExA(&versionInfo);
    snd_IsWinNT_6E1958 = (versionInfo.dwPlatformId != VER_PLATFORM_WIN32_WINDOWS);
    snd_MixBuffer_6E1970 = 0;
    retCode = 1;
    snd_DeviceCount_7C3B4C = 0;
    if (!DirectSoundEnumerateA(snd_pDSEnumCallback_59813E, 0)) {
        for (i = 0; i < snd_DeviceCount_7C3B4C; ++i) {
            if (snd_DeviceList_7C1D80[i].isPrimary) {
                createHr = DirectSoundCreate(0, &snd_DirectSound_7C3B48, 0);
            } else {
                createHr = DirectSoundCreate(&snd_DeviceList_7C1D80[i].guid,
                                             &snd_DirectSound_7C3B48, 0);
            }
            if (!createHr) {
                hr = snd_DirectSound_7C3B48->lpVtbl->SetCooperativeLevel(
                    snd_DirectSound_7C3B48, hwnd, DSSCL_EXCLUSIVE);
                if (hr) {
                    snd_DSErrorTrace_597ECE(COULD_NOT_SET_COOPERATIVE_LEVEL_63F4CC, hr);
                } else {
                    memset(&caps, 0, sizeof(DSCAPS));
                    caps.dwSize = sizeof(DSCAPS);
                    hr = snd_DirectSound_7C3B48->lpVtbl->GetCaps(snd_DirectSound_7C3B48, &caps);
                    if (hr) {
                        snd_DSErrorTrace_597ECE(COULD_NOT_GET_DIRECTSOUND_CAPABILITIES_63F4A4, hr);
                    } else {
                        *outStereo = (caps.dwFlags & DSCAPS_PRIMARYSTEREO) != 0;
                        *outBitsPerSample = (caps.dwFlags & DSCAPS_PRIMARY16BIT) != 0 ? 16 : 8;
                        memset(&primaryDesc, 0, sizeof(DSBUFFERDESC1));
                        primaryDesc.dwSize = sizeof(DSBUFFERDESC1);
                        primaryDesc.dwFlags = DSBCAPS_PRIMARYBUFFER;
                        primaryDesc.dwBufferBytes = 0;
                        primaryDesc.lpwfxFormat = 0;
                        hr = snd_DirectSound_7C3B48->lpVtbl->CreateSoundBuffer(
                            snd_DirectSound_7C3B48, (LPCDSBUFFERDESC)&primaryDesc,
                            &snd_PrimaryBuffer_7C3B44, 0);
                        if (hr) {
                            snd_DSErrorTrace_597ECE(COULD_NOT_CREATE_PRIMARY_SOUND_BUFFER_63F47C, hr);
                        } else {
                            snd_ActiveDeviceIndex_7C3B7C = (uint16_t)i;
                            retCode = snd_NegotiateFormat_597BD2(frequency, outStereo,
                                                                 outBitsPerSample,
                                                                 outBufferSamples, outDeviceName);
                            if (!retCode) {
                                return 0;
                            }
                        }
                    }
                }
                snd_DirectSound_7C3B48->lpVtbl->Release(snd_DirectSound_7C3B48);
            }
        }
    }
    snd_DirectSound_7C3B48 = 0;
    return retCode;
}

/** @brief DirectSoundEnumerateA callback: appends one snd_ds_device entry.
 *  Original: snd.c */
static BOOL CALLBACK snd_pDSEnumCallback_59813E(LPGUID guid, LPCSTR description,
                                                LPCSTR module, LPVOID context) {
    (void)module;
    (void)context;
    if (guid) {
        snd_DeviceList_7C1D80[snd_DeviceCount_7C3B4C].guid = *guid;
        snd_DeviceList_7C1D80[snd_DeviceCount_7C3B4C].isPrimary = 0;
    } else {
        snd_DeviceList_7C1D80[snd_DeviceCount_7C3B4C].isPrimary = 1;
    }
    strcpy(snd_DeviceList_7C1D80[snd_DeviceCount_7C3B4C].name, description);
    return ++snd_DeviceCount_7C3B4C < 8u;
}

bool snd_ReleaseSecondaryBuffer_5981ED(void) {
    bool retCode = 0;

    if (!snd_SecondaryBuffer_7C3B50->lpVtbl->Stop(snd_SecondaryBuffer_7C3B50)) {
        WaitForSingleObject(snd_MixSemaphore_6E195C, INFINITE);
        snd_TeardownTimer_597B39();
        retCode = snd_SecondaryBuffer_7C3B50->lpVtbl->Release(snd_SecondaryBuffer_7C3B50) == 0;
        ReleaseSemaphore(snd_MixSemaphore_6E195C, 1, 0);
    }
    return retCode;
}

bool snd_TeardownDirectSound_59824F(void) {
    bool retCode = 0;

    if (snd_DirectSound_7C3B48) {
        if (!snd_SecondaryBuffer_7C3B50->lpVtbl->Stop(snd_SecondaryBuffer_7C3B50)) {
            WaitForSingleObject(snd_MixSemaphore_6E195C, INFINITE);
            snd_TeardownTimer_597B39();
            if (!snd_SecondaryBuffer_7C3B50->lpVtbl->Release(snd_SecondaryBuffer_7C3B50)
                && !snd_PrimaryBuffer_7C3B44->lpVtbl->Release(snd_PrimaryBuffer_7C3B44)) {
                retCode = snd_DirectSound_7C3B48->lpVtbl->Release(snd_DirectSound_7C3B48) != 0;
            }
            ReleaseSemaphore(snd_MixSemaphore_6E195C, 1, 0);
        }
    } else {
        retCode = 1;
    }
    CloseHandle(snd_MixSemaphore_6E195C);
    if (snd_MixBuffer_6E1970) {
        free(snd_MixBuffer_6E1970);
    }
    return retCode;
}

/** @brief Opens DirectSound and configures the mixer (snd_Initialize_593C34 path). */
int __fastcall snd_CreateDevice_598314(HWND hwnd, unsigned int *frequency, uint16_t maxChannels,
                                       char flags, int config, char levelFlags) {
    uint8_t retCode;
    uint8_t bitsPerSample;
    uint8_t stereo;
    int bufferSamples;

    bitsPerSample = 16;
    stereo = 1;
    retCode = (uint8_t)snd_InitDirectSound_597EDE(hwnd, frequency, &stereo, &bitsPerSample,
                                                  &bufferSamples, snd_DeviceName_7DE706);
    if (!retCode) {
        return (uint8_t)snd_ConfigureMixer_59838A(*frequency, (char)stereo, bitsPerSample,
                                                  bufferSamples, maxChannels, flags, config,
                                                  levelFlags);
    }
    return retCode;
}

char __fastcall snd_ConfigureMixer_59838A(unsigned int frequency, char stereo,
                                          uint8_t bitsPerSample, int bufferSamples,
                                          uint16_t maxChannels, char flags, int config,
                                          char levelFlags) {
    unsigned int ticksPerBuffer;
    unsigned int bytesPerFrame;
    char retCode;

    ticksPerBuffer = (frequency / 0x32u) & ~0xFu;
    snd_TicksPerBuffer_7CCBCC = (int)ticksPerBuffer;
    if (bitsPerSample == 16) {
        retCode = snd_AllocMixer_59AA30(snd_MixerContext_7C2640, maxChannels, frequency, 17, flags,
                                        bufferSamples, config, levelFlags);
    } else {
        retCode = snd_AllocMixer_59AA30(snd_MixerContext_7C2640, maxChannels, frequency, 8, flags,
                                        bufferSamples, config, levelFlags);
    }
    if (!retCode) {
        snd_Frequency_7DE700 = (int)frequency;
        snd_ActiveBitsPerSample_7DE705 = bitsPerSample;
        snd_ActiveStereo_7DE704 = (uint8_t)stereo;
        strcpy(snd_DriverVersion_7DE806, DIRECTSOUND_V2_0_NOV_10_1998_63F4EC);
        if (stereo) {
            bytesPerFrame = (unsigned int)((int)bitsPerSample >> 2);
        } else {
            bytesPerFrame = (unsigned int)((int)bitsPerSample >> 3);
        }
        snd_BytesPerFrame_6E1968 = bytesPerFrame;
        snd_FramesMixed_6E1974 = 0;
        snd_MixerInitialized_6E19A0 = 1;
    }
    return retCode;
}

/** @brief Recreates the secondary buffer on the open device and configures the mixer. */
int __fastcall snd_InitDriver_598499(unsigned int *frequency, uint16_t maxChannels, int config,
                                     char levelFlags) {
    uint8_t retCode;
    uint8_t bitsPerSample;
    uint8_t stereo;
    int bufferSamples;

    bitsPerSample = 16;
    stereo = 1;
    retCode = (uint8_t)snd_NegotiateFormat_597BD2(frequency, &stereo, &bitsPerSample,
                                                  &bufferSamples, snd_DeviceName_7DE706);
    if (!retCode) {
        return (uint8_t)snd_ConfigureMixer_59838A(*frequency, (char)stereo, bitsPerSample,
                                                  bufferSamples, maxChannels, 1, config,
                                                  levelFlags);
    }
    return retCode;
}

/** @brief Clears snd_MixerInitialized_6E19A0, snd_TeardownDirectSound_59824F, snd_FreeMixer_59AAE9. */
void snd_FullShutdown_59850B(void) {
    snd_MixerInitialized_6E19A0 = 0;
    snd_TeardownDirectSound_59824F();
    snd_FreeMixer_59AAE9();
}

/** @brief snd_ReleaseSecondaryBuffer_5981ED + snd_FreeMixer_59AAE9 (IDirectSound and primary stay
 *  open). */
void snd_LightShutdown_598521(void) {
    snd_ReleaseSecondaryBuffer_5981ED();
    snd_FreeMixer_59AAE9();
}

/* CRT __ftol (0x59E130): truncating float-to-int conversion. */
static int snd_ftol_59E130(double x) {
    return (int)x;
}
