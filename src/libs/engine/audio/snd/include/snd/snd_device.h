#pragma once

/**
 * @file snd_device.h
 * @brief DirectSound output backend: device enumeration, primary/secondary
 *        buffer management, format negotiation, the periodic mix trigger, and
 *        the per-tick mix-buffer pump.
 *
 * Original source file: snd.c (binary).
 */

#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief One enumerated DirectSound device descriptor (276 B).
 *
 * Original: snd_ds_device (snd.c, snd_DeviceList_7C1D80[8]).
 */
typedef struct snd_ds_device {
    GUID guid;       /* +0x00 driver GUID (unset for the primary driver) */
    char isPrimary;  /* +0x10 1 = enumerated with a NULL GUID */
    char name[259];  /* +0x11 device description */
} snd_ds_device;

_Static_assert(sizeof(snd_ds_device) == 276, "snd_ds_device size");
_Static_assert(offsetof(snd_ds_device, guid) == 0x00, "snd_ds_device.guid");
_Static_assert(offsetof(snd_ds_device, isPrimary) == 0x10, "snd_ds_device.isPrimary");
_Static_assert(offsetof(snd_ds_device, name) == 0x11, "snd_ds_device.name");

/* Device list + active selection. */
extern snd_ds_device snd_DeviceList_7C1D80[8];
extern uint16_t snd_DeviceCount_7C3B4C;
extern uint16_t snd_ActiveDeviceIndex_7C3B7C;

/* DirectSound COM interfaces + buffer state. */
extern IDirectSound *snd_DirectSound_7C3B48;
extern IDirectSoundBuffer *snd_PrimaryBuffer_7C3B44;
extern IDirectSoundBuffer *snd_SecondaryBuffer_7C3B50;
extern IDirectSoundNotify *snd_Notify_7C3B40;
extern DSBCAPS snd_SecondaryBufferCaps_7C3B60;
extern WAVEFORMATEX snd_WaveFormat_7C2620;

extern char snd_IsWinNT_6E1958;
extern void *snd_MixBuffer_6E1970;
extern DWORD snd_MixBufferWritePos_6E196C;
extern int snd_MixAheadBytes_6E199C;

/* Active output format published by snd_ConfigureMixer_59838A. */
extern uint8_t snd_ActiveStereo_7DE704;
extern uint8_t snd_ActiveBitsPerSample_7DE705;
extern char snd_DeviceName_7DE706[256];
extern char snd_DriverVersion_7DE806[258];

/* Timer / notify-thread feed. */
extern HANDLE snd_NotifySemaphore_6E1984;
extern char snd_OutputPaused_6E1964;

/**
 * @brief Loads the mixer-thread FPU control word 0x007F (24-bit precision).
 *
 * Original: snd.c
 */
void snd_ResetFPU_5977CC(void);

/**
 * @brief Copies byteCount/4 dwords from src to dst.
 * @param dst Destination (DS buffer region).
 * @param src Source (staging buffer).
 * @param byteCount Byte count, multiple of 4.
 * @details Do-while loop on byteCount >> 2: a byteCount below 4 wraps the counter and copies 4 GB
 *          (callers always pass multiples of 16 frames).
 *
 * Original: snd.c
 */
void snd_DwordCopy_597549(void *dst, const void *src, unsigned int byteCount);

/**
 * @brief Starts the mix trigger: IDirectSoundNotify thread or winmm timer fallback.
 * @param tickMs Mix period in ms (40).
 * @param bufferSamples Secondary-buffer length in frames.
 * @param frequency Output rate in Hz.
 */
void __fastcall snd_SetupMixTimer_59789B(int tickMs, unsigned int bufferSamples,
                                         unsigned int frequency);

/**
 * @brief Stop the mix trigger.
 */
void snd_TeardownTimer_597B39(void);

/**
 * @brief Empty DirectSound error report hook (the release build drops the trace).
 * @param message Error text (COULD_NOT_* string).
 * @param hr HRESULT of the failed call.
 *
 * Original: snd.c
 */
void __fastcall snd_DSErrorTrace_597ECE(const char *message, HRESULT hr);

/**
 * @brief Sets the primary format, creates the secondary buffer and starts the pump.
 * @param frequency Output rate in Hz (read only).
 * @param stereo 0 = mono, else stereo (read only).
 * @param bitsPerSample 8 or 16 (read only).
 * @param outBufferSamples Receives the secondary buffer length in frames.
 * @param outDeviceName Receives snd_DeviceList_7C1D80[snd_ActiveDeviceIndex_7C3B7C].name.
 * @return 0 on success, 1 on a DirectSound failure, 3 if the staging malloc failed.
 */
char __fastcall snd_NegotiateFormat_597BD2(unsigned int *frequency, uint8_t *stereo,
                                           uint8_t *bitsPerSample, int *outBufferSamples,
                                           char *outDeviceName);

/**
 * @brief Enumerates DirectSound devices and opens the first one that works.
 * @param hwnd Cooperative-level window.
 * @param frequency Output rate in Hz (read only, passed through).
 * @param outStereo Receives 1 if the primary buffer supports stereo.
 * @param outBitsPerSample Receives 16 or 8.
 * @param outBufferSamples Receives the secondary buffer length in frames.
 * @param outDeviceName Receives the device description.
 * @return 0 on success, else the last snd_NegotiateFormat_597BD2 code or 1.
 */
char __fastcall snd_InitDirectSound_597EDE(HWND hwnd, unsigned int *frequency, uint8_t *outStereo,
                                           uint8_t *outBitsPerSample, int *outBufferSamples,
                                           char *outDeviceName);

/**
 * @brief Stop + release the secondary buffer only.
 */
bool snd_ReleaseSecondaryBuffer_5981ED(void);

/**
 * @brief Full DirectSound interface teardown.
 */
bool snd_TeardownDirectSound_59824F(void);

/**
 * @brief Mixer pump: renders the DS write window tick by tick and submits it.
 */
void snd_MixBufferFill_59756E(void);

/**
 * @brief Allocates the mixer and publishes the active output format.
 * @param frequency Output rate in Hz.
 * @param stereo 0 = mono, non-zero = stereo.
 * @param bitsPerSample 8 or 16.
 * @param bufferSamples Secondary-buffer size in frames.
 * @param maxChannels Voice count.
 * @param flags Mixer flags (unused by the MMX path).
 * @param config perChannelMix select.
 * @param levelFlags outputLevelMode.
 * @return snd_AllocMixer_59AA30 result (0 = success).
 *
 * Original: snd.c
 */
char __fastcall snd_ConfigureMixer_59838A(unsigned int frequency, char stereo,
                                          uint8_t bitsPerSample, int bufferSamples,
                                          uint16_t maxChannels, char flags, int config,
                                          char levelFlags);

#ifdef __cplusplus
}
#endif
